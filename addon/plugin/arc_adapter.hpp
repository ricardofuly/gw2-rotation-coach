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

// Statechanges newer than the vendored ArcDPS.h (see ArcDPS evtc README).
constexpr uint8_t kCbtsBuffApply = 69;
constexpr uint8_t kCbtsBuffRemoveSingle = 71;
constexpr uint8_t kCbtsBuffRemoveAll = 72;

/// Squad = realtime area events (buffs, combat, weapon swap; damage arrives ~2 s late).
/// Local = chatbox events (damage, immediately). ArcDPS sends no skill activations in realtime.
enum class Channel { Squad, Local };

/// Translates ArcDPS combat events of the local player into neutral core events.
class ArcAdapter {
 public:
  std::vector<Event> translate(const ArcDPS::CombatEvent& ev, const ArcDPS::AgentShort* src,
                               const ArcDPS::AgentShort* dst, Channel channel = Channel::Squad);
  void reset() { pending_.reset(); }

 private:
  std::optional<uint32_t> pending_;  // skill whose activation started but has not finished yet
};

}  // namespace rc::plugin
