#include <doctest/doctest.h>
#include "clock_sync.hpp"

using namespace rc::plugin;

TEST_CASE("without a reference, events are stamped with arrival time") {
  ClockSync c;
  CHECK(c.toAddonTime(1000, 500000, false) == 500000u);
}

TEST_CASE("local (immediate) events set the offset; squad events are mapped back in time") {
  ClockSync c;
  CHECK(c.toAddonTime(1782075, 136050000, true) == 136050000u);
  // the same hit arrives ~2.5 s later on the squad channel, with nearly the same ArcDPS time
  CHECK(c.toAddonTime(1782056, 136052500, false) == 136049981u);
}

TEST_CASE("the offset follows the smallest observed delay") {
  ClockSync c;
  c.toAddonTime(1000, 100050, true);  // arrived 50 ms late
  CHECK(c.toAddonTime(2000, 101000, true) == 101000u);  // smaller delay wins
  CHECK(c.toAddonTime(3000, 999999, false) == 102000u);
}
