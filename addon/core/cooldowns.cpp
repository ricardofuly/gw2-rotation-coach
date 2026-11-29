#include "core/cooldowns.hpp"

#include <cmath>

namespace rc {

CooldownTracker::CooldownTracker(const SkillInfoProvider& info, const Rotation& rotation, double alacrityRate)
    : info_(info), rotation_(rotation), rate_(alacrityRate) {}

double CooldownTracker::effectiveAt(uint64_t nowMs) const {
  if (nowMs <= clockRealMs_) return clockEffMs_;
  return clockEffMs_ + static_cast<double>(nowMs - clockRealMs_) * (alacrity_ ? 1.0 + rate_ : 1.0);
}

std::optional<uint32_t> CooldownTracker::rechargeMs(uint32_t skill) const {
  auto it = rotation_.skills.find(skill);
  if (it != rotation_.skills.end() && it->second.rechargeMs) return it->second.rechargeMs;
  return info_.baseRechargeMs(skill);
}

void CooldownTracker::onEvent(const Event& e, const PlayerState& state) {
  // Advance the recharge clock to this event with the alacrity state that was active until now.
  clockEffMs_ = effectiveAt(e.timeMs);
  if (e.timeMs > clockRealMs_) clockRealMs_ = e.timeMs;
  alacrity_ = state.buffStacks(kAlacrity) > 0;

  if (e.kind == EvKind::CastFire) {
    auto r = rechargeMs(e.skillId);
    if (r && *r > 0) readyEff_[e.skillId] = clockEffMs_ + *r;
    else readyEff_.erase(e.skillId);
  }
}

bool CooldownTracker::ready(uint32_t skill, uint64_t nowMs) const { return remainingMs(skill, nowMs) == 0; }

uint32_t CooldownTracker::remainingMs(uint32_t skill, uint64_t nowMs) const {
  auto it = readyEff_.find(skill);
  if (it == readyEff_.end()) return 0;
  double left = it->second - effectiveAt(nowMs);
  if (left <= 0) return 0;
  return static_cast<uint32_t>(std::ceil(left / (alacrity_ ? 1.0 + rate_ : 1.0)));
}

void CooldownTracker::reset() {
  readyEff_.clear();
  alacrity_ = false;
  clockEffMs_ = static_cast<double>(clockRealMs_);
}

}  // namespace rc
