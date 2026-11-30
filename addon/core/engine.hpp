#pragma once
#include <unordered_map>
#include <unordered_set>
#include <string>
#include <string_view>
#include <vector>
#include "core/cooldowns.hpp"
#include "core/events.hpp"
#include "core/player_state.hpp"
#include "core/rotation.hpp"

namespace rc {

struct EngineConfig {
  uint32_t openerSkipWindow = 2;
  uint32_t maxDeviations = 3;
  uint32_t previewLength = 4;
  uint32_t deviationFlashMs = 800;
  double alacrityRate = 0.25;
};

enum class Mode { Opener, Priority };

struct Recommendation {
  std::vector<uint32_t> queue;      // queue[0] = use now
  std::vector<uint32_t> readyInMs;  // per queue entry: recharge left right now (0 = ready)
  size_t openerDone = 0, openerTotal = 0;
  bool needSwap = false;  // queue[0] is a weapon skill of the other weapon set
  Mode mode = Mode::Opener;
  bool paused = false;
  bool recentDeviation = false;
};

/// Opener → priority rotation engine. Never punishes: it always recomputes from what really happened.
class RotationEngine {
 public:
  RotationEngine(Rotation rotation, const SkillInfoProvider& info, EngineConfig cfg);
  RotationEngine(const RotationEngine&) = delete;
  RotationEngine& operator=(const RotationEngine&) = delete;

  void onEvent(const Event& e);
  /// A bound key was pressed. Resolves it to the non-damaging rotation skill in that slot (damaging skills
  /// are detected from their hits) and counts it as used. "swap" toggles the weapon set.
  std::optional<uint32_t> onSlotPress(std::string_view slot, uint64_t nowMs);
  void tick(uint64_t nowMs);
  Recommendation current(uint64_t nowMs) const;
  void reset();
  const Rotation& rotation() const { return rotation_; }

 private:
  bool isFiller(uint32_t skill) const;  // no recharge → auto-attack/filler
  bool isNewCast(uint32_t skill, uint64_t t) const;
  std::string slotOf(uint32_t skill) const;
  std::optional<int> weaponSetOf(uint32_t skill) const;  // rule condition, else learned from use
  bool pausedAt(uint64_t nowMs) const;
  void restartOpener();
  void handleCast(uint32_t skill, uint64_t t, uint32_t expected);
  void flash(uint64_t t) { lastDeviationMs_ = t; hasDeviation_ = true; }

  Rotation rotation_;
  const SkillInfoProvider& info_;
  EngineConfig cfg_;
  PlayerState state_;
  CooldownTracker cooldowns_;
  std::unordered_set<uint32_t> all_;
  std::vector<uint32_t> ordered_;               // rotation skills in file order (deterministic key resolution)
  std::unordered_set<uint32_t> damageSeen_;     // skills observed dealing damage this session
  std::unordered_map<uint32_t, int> learnedSet_; // weapon skill → weapon set it was used on

  Mode mode_ = Mode::Opener;
  size_t cursor_ = 0;
  uint32_t deviations_ = 0;
  bool hasDeviation_ = false;
  uint64_t lastDeviationMs_ = 0;
  bool paused_ = false;
  uint64_t lastDamageMs_ = 0;
  bool sawDamage_ = false;
  uint64_t target_ = 0;
  std::unordered_map<uint64_t, uint64_t> lastHit_;  // foe → last time the player damaged it
};

}  // namespace rc
