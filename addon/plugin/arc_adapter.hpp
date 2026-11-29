#pragma once
#include <optional>
#include <vector>
#include "arcdps/ArcDPS.h"
#include "core/events.hpp"

namespace rc::plugin {

/// Payload of the Nexus event EV_ARCDPS_COMBATEVENT_LOCAL_RAW (RaidcoreGG/GW2-Arcdps-Integration).
struct EvCombatData {
  ArcDPS::CombatEvent* ev;
  ArcDPS::AgentShort* src;
  ArcDPS::AgentShort* dst;
  char* skillname;
  uint64_t id;
  uint64_t revision;
};

/// Translates ArcDPS combat events of the local player into neutral core events.
class ArcAdapter {
 public:
  std::vector<Event> translate(const ArcDPS::CombatEvent& ev, const ArcDPS::AgentShort* src,
                               const ArcDPS::AgentShort* dst);
  void reset() { pending_.reset(); }

 private:
  std::optional<uint32_t> pending_;  // skill whose activation started but has not finished yet
};

}  // namespace rc::plugin
