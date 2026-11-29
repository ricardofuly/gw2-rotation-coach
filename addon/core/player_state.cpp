#include "core/player_state.hpp"

namespace rc {

void PlayerState::onEvent(const Event& e) {
  switch (e.kind) {
    case EvKind::WeaponSwap:
      if (e.value == 1 || e.value == 2) weaponSet_ = e.value;
      break;
    case EvKind::BuffApply:
      ++buffs_[e.skillId];
      break;
    case EvKind::BuffRemove: {
      auto it = buffs_.find(e.skillId);
      if (it == buffs_.end()) break;
      it->second = e.value <= 0 ? 0 : it->second - e.value;
      if (it->second <= 0) buffs_.erase(it);
      break;
    }
    case EvKind::CastFire:
      casts_[e.skillId] = Cast{e.timeMs, ++seq_};
      break;
    default:
      break;
  }
}

int PlayerState::buffStacks(uint32_t buff) const {
  auto it = buffs_.find(buff);
  return it == buffs_.end() ? 0 : it->second;
}

std::optional<uint32_t> PlayerState::lastOf(const std::vector<uint32_t>& skills) const {
  std::optional<uint32_t> best;
  uint64_t bestSeq = 0;
  for (uint32_t s : skills) {
    auto it = casts_.find(s);
    if (it != casts_.end() && it->second.seq > bestSeq) {
      bestSeq = it->second.seq;
      best = s;
    }
  }
  return best;
}

std::optional<uint64_t> PlayerState::lastCastMs(uint32_t skill) const {
  auto it = casts_.find(skill);
  if (it == casts_.end()) return std::nullopt;
  return it->second.timeMs;
}

void PlayerState::reset() {
  weaponSet_ = 1;
  buffs_.clear();
  casts_.clear();
}

}  // namespace rc
