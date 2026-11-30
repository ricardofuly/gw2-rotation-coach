#pragma once
#include <cstdint>
#include <optional>
#include <string>

namespace rc {

constexpr uint32_t kAlacrity = 30328;
constexpr uint32_t kQuickness = 1187;

enum class EvKind {
  CastStart,
  CastFire,    // cast completed, or ArcDPS CANCEL_FIRE (skill went off)
  CastCancel,  // ArcDPS CANCEL_CANCEL (skill did not go off)
  WeaponSwap,  // value = new set (1 or 2)
  BuffApply,   // skillId = buff id
  BuffRemove,  // skillId = buff id, value = stacks removed (<= 0 means all)
  CombatEnter,
  CombatExit,
  DamageToTarget,  // targetId = enemy hit by the player
  SkillHit,        // direct hit by skillId on targetId; the first hit of a cast counts as using the skill
  MapChange,
};

struct Event {
  EvKind kind{};
  uint64_t timeMs = 0;
  uint32_t skillId = 0;
  int32_t value = 0;
  uint64_t targetId = 0;
};

struct SkillInfoProvider {
  virtual std::optional<uint32_t> baseRechargeMs(uint32_t skill) const = 0;
  /// Bar slot ("weapon1".."weapon5", "heal", "utility1".."utility3", "elite", "profession1".."profession5"); empty if unknown.
  virtual std::string slot(uint32_t) const { return {}; }
  /// True when the skill deals direct damage, so its use is detected from hits rather than key presses.
  virtual bool dealsDamage(uint32_t) const { return false; }
  virtual ~SkillInfoProvider() = default;
};

}  // namespace rc
