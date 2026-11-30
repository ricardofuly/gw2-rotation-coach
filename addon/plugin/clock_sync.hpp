#pragma once
#include <cstdint>
#include <optional>

namespace rc::plugin {

/// ArcDPS event times use their own millisecond clock; the addon (keys, rendering) uses timeGetTime().
/// Local (chatbox) events arrive immediately, so they measure the offset between the two clocks;
/// squad events arrive ~2 s late and are mapped back with that offset.
class ClockSync {
 public:
  uint64_t toAddonTime(uint64_t arcTime, uint64_t arrival, bool immediate);

 private:
  std::optional<int64_t> offset_;  // addon time − ArcDPS time
};

}  // namespace rc::plugin
