#include "clock_sync.hpp"

#include <cstdlib>

namespace rc::plugin {

uint64_t ClockSync::toAddonTime(uint64_t arcTime, uint64_t arrival, bool immediate) {
  const int64_t observed = static_cast<int64_t>(arrival) - static_cast<int64_t>(arcTime);
  if (immediate) {
    // Keep the smallest delay seen; re-sync if the clocks jumped (e.g. ArcDPS restarted).
    if (!offset_ || observed < *offset_ || std::llabs(observed - *offset_) > 60000) offset_ = observed;
  }
  if (!offset_) return arrival;
  return static_cast<uint64_t>(static_cast<int64_t>(arcTime) + *offset_);
}

}  // namespace rc::plugin
