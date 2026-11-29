#pragma once
#include <unordered_map>
#include "core/events.hpp"
#include "core/player_state.hpp"
#include "core/rotation.hpp"

namespace rc {

/// Estimates skill cooldowns. Recharge = rotation override, else API value, else none.
/// While alacrity is up, recharge runs (1 + alacrityRate) times faster.
class CooldownTracker {
 public:
  CooldownTracker(const SkillInfoProvider& info, const Rotation& rotation, double alacrityRate);
  void onEvent(const Event& e, const PlayerState& state);
  bool ready(uint32_t skill, uint64_t nowMs) const;
  uint32_t remainingMs(uint32_t skill, uint64_t nowMs) const;
  std::optional<uint32_t> rechargeMs(uint32_t skill) const;
  void reset();

 private:
  double effectiveAt(uint64_t nowMs) const;  // "recharge clock", advances faster under alacrity

  const SkillInfoProvider& info_;
  const Rotation& rotation_;
  double rate_;
  bool alacrity_ = false;
  uint64_t clockRealMs_ = 0;
  double clockEffMs_ = 0;
  std::unordered_map<uint32_t, double> readyEff_;
};

}  // namespace rc
