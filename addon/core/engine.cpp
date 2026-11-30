#include "core/engine.hpp"

#include <algorithm>
#include <limits>
#include <unordered_map>

namespace rc {
namespace {

constexpr uint64_t kPreviewCastMs = 1000;  // assumed time per cast when simulating the preview
// A new foe only counts as a new target once the previous one has not been hit for this long
// (cleave and adds make consecutive hits alternate between foes).
constexpr uint64_t kTargetSwitchMs = 1500;
// Hits of a skill without recharge closer than this are one cast (multi-hit auto-attacks).
constexpr uint64_t kMinRepeatMs = 250;

bool conditionHolds(const Condition& c, const PlayerState& s, uint64_t now) {
  switch (c.type) {
    case CondType::WeaponSet:
      return s.weaponSet() == c.set;
    case CondType::Buff: {
      int n = s.buffStacks(c.buff);
      switch (c.op) {
        case BuffOp::Present: return n > 0;
        case BuffOp::Absent: return n == 0;
        case BuffOp::Gte: return n >= c.stacks;
        case BuffOp::Lte: return n <= c.stacks;
      }
      return false;
    }
    case CondType::LastOf:
      return s.lastOf(c.skills) == c.is;
    case CondType::SinceCast: {
      auto last = s.lastCastMs(c.skill);
      return !last || now < *last || now - *last >= c.minMs;
    }
  }
  return false;
}

bool ruleHolds(const Rule& r, const PlayerState& s, uint64_t now) {
  return std::all_of(r.when.begin(), r.when.end(), [&](const Condition& c) { return conditionHolds(c, s, now); });
}

/// Picks the next priority skill. readyAt(skill) gives when the skill is usable.
template <class ReadyAt>
std::optional<std::pair<uint32_t, uint64_t>> pickPriority(const Rotation& rot, const PlayerState& s, uint64_t now,
                                                          ReadyAt readyAt) {
  std::optional<std::pair<uint32_t, uint64_t>> soonestEligible, soonestAny;
  for (const Rule& rule : rot.priority) {
    uint64_t at = readyAt(rule.skill);
    bool eligible = ruleHolds(rule, s, now);
    if (eligible && at <= now) return std::make_pair(rule.skill, now);
    if (eligible && (!soonestEligible || at < soonestEligible->second)) soonestEligible = std::make_pair(rule.skill, at);
    if (!soonestAny || at < soonestAny->second) soonestAny = std::make_pair(rule.skill, at);
  }
  return soonestEligible ? soonestEligible : soonestAny;
}

}  // namespace

RotationEngine::RotationEngine(Rotation rotation, const SkillInfoProvider& info, EngineConfig cfg)
    : rotation_(std::move(rotation)), info_(info), cfg_(cfg), cooldowns_(info_, rotation_, cfg.alacrityRate),
      all_(rotation_.allSkills()) {
  auto add = [this](uint32_t s) {
    if (std::find(ordered_.begin(), ordered_.end(), s) == ordered_.end()) ordered_.push_back(s);
  };
  for (const auto& st : rotation_.opener) add(st.skill);
  for (const auto& r : rotation_.priority) add(r.skill);
  for (uint32_t s : all_) add(s);
  reset();
}

bool RotationEngine::isFiller(uint32_t skill) const {
  auto r = cooldowns_.rechargeMs(skill);
  return !r || *r == 0;
}

bool RotationEngine::isNewCast(uint32_t skill, uint64_t t) const {
  auto last = state_.lastCastMs(skill);
  if (!last || t < *last) return true;
  auto r = cooldowns_.rechargeMs(skill);
  const uint64_t threshold = (r && *r > 0) ? *r / 2 : kMinRepeatMs;
  return t - *last >= threshold;
}

std::string RotationEngine::slotOf(uint32_t skill) const {
  auto it = rotation_.skills.find(skill);
  if (it != rotation_.skills.end() && !it->second.slot.empty()) return it->second.slot;
  return info_.slot(skill);
}

std::optional<int> RotationEngine::weaponSetOf(uint32_t skill) const {
  for (const Rule& rule : rotation_.priority)
    if (rule.skill == skill)
      for (const Condition& c : rule.when)
        if (c.type == CondType::WeaponSet) return c.set;
  auto it = learnedSet_.find(skill);
  if (it != learnedSet_.end()) return it->second;
  return std::nullopt;
}

std::optional<uint32_t> RotationEngine::onSlotPress(std::string_view slot, uint64_t nowMs) {
  if (slot == "swap") {
    onEvent(Event{EvKind::WeaponSwap, nowMs, 0, 3 - state_.weaponSet()});
    return std::nullopt;
  }
  std::vector<uint32_t> candidates;
  for (uint32_t s : ordered_)
    if (slotOf(s) == slot && !info_.dealsDamage(s) && !damageSeen_.count(s) && cooldowns_.ready(s, nowMs))
      candidates.push_back(s);
  if (candidates.empty()) return std::nullopt;

  // What the queue expects next; else a priority rule whose conditions hold right now. Never a skill that is
  // neither (e.g. a shroud skill sharing the key with a weapon skill while out of shroud).
  std::optional<uint32_t> pick;
  const auto rec = current(nowMs);
  for (uint32_t q : rec.queue)
    if (!pick && std::find(candidates.begin(), candidates.end(), q) != candidates.end()) pick = q;
  for (const Rule& rule : rotation_.priority)
    if (!pick && std::find(candidates.begin(), candidates.end(), rule.skill) != candidates.end() &&
        ruleHolds(rule, state_, nowMs))
      pick = rule.skill;
  if (!pick) return std::nullopt;

  onEvent(Event{EvKind::CastFire, nowMs, *pick});
  return pick;
}

bool RotationEngine::pausedAt(uint64_t nowMs) const {
  return paused_ || (sawDamage_ && nowMs >= lastDamageMs_ && nowMs - lastDamageMs_ >= rotation_.pauseAfterMs);
}

void RotationEngine::restartOpener() {
  mode_ = rotation_.opener.empty() ? Mode::Priority : Mode::Opener;
  cursor_ = 0;
  deviations_ = 0;
  hasDeviation_ = false;
}

void RotationEngine::reset() {
  restartOpener();
  state_.reset();
  cooldowns_.reset();
  paused_ = false;
  sawDamage_ = false;
  lastDamageMs_ = 0;
  target_ = 0;
  lastHit_.clear();
}

void RotationEngine::tick(uint64_t nowMs) {
  if (pausedAt(nowMs)) paused_ = true;
}

void RotationEngine::onEvent(const Event& e) {
  if (e.kind == EvKind::MapChange) { reset(); return; }

  if (e.kind == EvKind::SkillHit) {
    // The first hit of a cast stands in for the cast itself (ArcDPS has no realtime activations).
    if (all_.count(e.skillId)) {
      damageSeen_.insert(e.skillId);
      if (isNewCast(e.skillId, e.timeMs)) onEvent(Event{EvKind::CastFire, e.timeMs, e.skillId});
    }
    onEvent(Event{EvKind::DamageToTarget, e.timeMs, e.skillId, 0, e.targetId});
    return;
  }

  // Coming back after a pause: the first rotation cast (which arrives before its damage) restarts the opener.
  if (e.kind == EvKind::CastFire && all_.count(e.skillId) && sawDamage_ && pausedAt(e.timeMs)) {
    if (rotation_.restarts(RestartOn::AfterPause)) restartOpener();
    paused_ = false;
    lastDamageMs_ = e.timeMs;  // activity resumed; the damage that follows is not another restart
  }

  // What we recommended right before this event, to judge deviations in priority mode.
  uint32_t expected = 0;
  if (e.kind == EvKind::CastFire && all_.count(e.skillId)) {
    auto rec = current(e.timeMs);
    if (!rec.queue.empty()) expected = rec.queue[0];
  }

  state_.onEvent(e);
  cooldowns_.onEvent(e, state_);

  switch (e.kind) {
    case EvKind::CombatExit:
      if (rotation_.restarts(RestartOn::ExitCombat)) reset();
      else paused_ = true;
      break;
    case EvKind::DamageToTarget: {
      const bool wasPaused = pausedAt(e.timeMs);
      bool newTarget = false;
      if (target_ != 0 && e.targetId != 0 && e.targetId != target_) {
        auto prev = lastHit_.find(target_);
        auto mine = lastHit_.find(e.targetId);
        const bool prevQuiet = prev == lastHit_.end() || e.timeMs - prev->second >= kTargetSwitchMs;
        const bool freshFoe = mine == lastHit_.end() || e.timeMs - mine->second >= kTargetSwitchMs;
        newTarget = prevQuiet && freshFoe;
      }
      if ((wasPaused && sawDamage_ && rotation_.restarts(RestartOn::AfterPause)) ||
          (newTarget && rotation_.restarts(RestartOn::NewTarget)))
        restartOpener();
      paused_ = false;
      sawDamage_ = true;
      lastDamageMs_ = e.timeMs;
      if (e.targetId != 0) {
        target_ = e.targetId;
        lastHit_[e.targetId] = e.timeMs;
        if (lastHit_.size() > 64)  // forget foes not hit for a while
          for (auto it = lastHit_.begin(); it != lastHit_.end();)
            it = e.timeMs - it->second > 30000 ? lastHit_.erase(it) : std::next(it);
      }
      break;
    }
    case EvKind::CastFire:
      if (slotOf(e.skillId).rfind("weapon", 0) == 0) learnedSet_[e.skillId] = state_.weaponSet();
      if (all_.count(e.skillId)) handleCast(e.skillId, e.timeMs, expected);
      break;
    default:
      break;
  }
}

void RotationEngine::handleCast(uint32_t skill, uint64_t t, uint32_t expected) {
  if (mode_ == Mode::Priority) {
    if (skill != expected && !isFiller(skill)) flash(t);
    return;
  }

  // Opener: expected step, or a step within the skip window (optional steps don't use up the window).
  uint32_t skipped = 0;
  for (size_t j = cursor_; j < rotation_.opener.size(); ++j) {
    if (rotation_.opener[j].skill == skill) {
      cursor_ = j + 1;
      if (cursor_ >= rotation_.opener.size()) mode_ = Mode::Priority;
      return;
    }
    if (!rotation_.opener[j].optional && ++skipped > cfg_.openerSkipWindow) break;
  }

  if (isFiller(skill)) return;  // auto-attacks between opener steps are fine
  flash(t);
  if (++deviations_ >= cfg_.maxDeviations) mode_ = Mode::Priority;
}

Recommendation RotationEngine::current(uint64_t nowMs) const {
  Recommendation rec;
  rec.mode = mode_;
  rec.paused = pausedAt(nowMs);
  rec.openerTotal = rotation_.opener.size();
  rec.openerDone = mode_ == Mode::Opener ? cursor_ : rotation_.opener.size();
  rec.recentDeviation = hasDeviation_ && nowMs >= lastDeviationMs_ && nowMs - lastDeviationMs_ < cfg_.deviationFlashMs;

  // Simulate forward on copies of the state, assuming the player follows each recommendation.
  PlayerState sim = state_;
  std::unordered_map<uint32_t, uint64_t> readyAt;
  auto ready = [&](uint32_t s) -> uint64_t {
    auto it = readyAt.find(s);
    if (it != readyAt.end()) return it->second;
    return nowMs + cooldowns_.remainingMs(s, nowMs);
  };
  uint64_t t = nowMs;
  auto simCast = [&](uint32_t s) {
    rec.queue.push_back(s);
    rec.readyInMs.push_back(cooldowns_.remainingMs(s, nowMs));
    sim.onEvent(Event{EvKind::CastFire, t, s});
    auto r = cooldowns_.rechargeMs(s);
    readyAt[s] = t + (r ? *r : 0);
    t += kPreviewCastMs;
  };

  if (mode_ == Mode::Opener)
    for (size_t j = cursor_; j < rotation_.opener.size() && rec.queue.size() < cfg_.previewLength; ++j)
      simCast(rotation_.opener[j].skill);

  while (rec.queue.size() < cfg_.previewLength) {
    auto pick = pickPriority(rotation_, sim, t, ready);
    if (!pick) break;
    if (pick->second > t) t = pick->second;  // wait for the cooldown in the simulation
    simCast(pick->first);
  }
  if (!rec.queue.empty()) {
    const auto set = weaponSetOf(rec.queue[0]);
    rec.needSwap = set && *set != state_.weaponSet();
  }
  return rec;
}

}  // namespace rc
