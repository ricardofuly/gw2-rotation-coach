#pragma once
#include <cstdint>
#include <optional>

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
  virtual ~SkillInfoProvider() = default;
};

}  // namespace rc
