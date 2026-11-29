#pragma once
#include <unordered_map>
#include <vector>
#include "core/events.hpp"

namespace rc {

class PlayerState {
 public:
  void onEvent(const Event& e);
  int weaponSet() const { return weaponSet_; }
  int buffStacks(uint32_t buff) const;
  std::optional<uint32_t> lastOf(const std::vector<uint32_t>& skills) const;
  std::optional<uint64_t> lastCastMs(uint32_t skill) const;
  void reset();

 private:
  struct Cast { uint64_t timeMs; uint64_t seq; };
  int weaponSet_ = 1;
  uint64_t seq_ = 0;
  std::unordered_map<uint32_t, int> buffs_;
  std::unordered_map<uint32_t, Cast> casts_;
};

}  // namespace rc
