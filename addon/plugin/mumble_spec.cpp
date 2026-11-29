#include "mumble_spec.hpp"

#include <unordered_set>

namespace rc::plugin {

bool isEliteSpec(uint32_t id) {
  // Elite specialization IDs from the GW2 API (/v2/specializations, elite = true).
  // Expansions after End of Dragons use IDs >= 73, all of them elite.
  static const std::unordered_set<uint32_t> kElite = {5,  7,  18, 27, 34, 40, 43, 48, 52, 55, 56, 57, 58, 59,
                                                      60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72};
  return id >= 73 || kElite.count(id) > 0;
}

std::optional<SpecInfo> readSpec(const Mumble::Identity* identity) {
  if (!identity) return std::nullopt;
  static const char* kNames[] = {"",     "Guardian", "Warrior", "Engineer",    "Ranger",
                                 "Thief", "Elementalist", "Mesmer", "Necromancer", "Revenant"};
  const auto p = static_cast<unsigned>(identity->Profession);
  if (p == 0 || p >= std::size(kNames)) return std::nullopt;
  SpecInfo s{kNames[p], std::nullopt};
  if (isEliteSpec(identity->Specialization)) s.eliteSpec = identity->Specialization;
  return s;
}

}  // namespace rc::plugin
