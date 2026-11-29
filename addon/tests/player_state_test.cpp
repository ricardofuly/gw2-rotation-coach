#include <doctest/doctest.h>
#include "core/player_state.hpp"
#include "fakes.hpp"

using namespace rc;

TEST_CASE("weapon swap toggles set") {
  PlayerState s;
  CHECK(s.weaponSet() == 1);
  s.onEvent(ev(EvKind::WeaponSwap, 10, 0, 2));
  CHECK(s.weaponSet() == 2);
  s.onEvent(ev(EvKind::WeaponSwap, 20, 0, 1));
  CHECK(s.weaponSet() == 1);
}

TEST_CASE("buff stacks count apply/remove") {
  PlayerState s;
  s.onEvent(ev(EvKind::BuffApply, 1, 740));
  s.onEvent(ev(EvKind::BuffApply, 2, 740));
  s.onEvent(ev(EvKind::BuffApply, 3, 740));
  CHECK(s.buffStacks(740) == 3);
  s.onEvent(ev(EvKind::BuffRemove, 4, 740, 1));
  CHECK(s.buffStacks(740) == 2);
  s.onEvent(ev(EvKind::BuffRemove, 5, 740, 0));  // 0 = all stacks
  CHECK(s.buffStacks(740) == 0);
  s.onEvent(ev(EvKind::BuffRemove, 6, 740, 1));  // never negative
  CHECK(s.buffStacks(740) == 0);
}

TEST_CASE("lastOf returns most recent of group") {
  PlayerState s;
  CHECK_FALSE(s.lastOf({5492, 5494}).has_value());
  s.onEvent(ev(EvKind::CastFire, 100, 5492));
  s.onEvent(ev(EvKind::CastFire, 200, 999));
  s.onEvent(ev(EvKind::CastFire, 300, 5494));
  CHECK(s.lastOf({5492, 5494}) == 5494u);
  s.onEvent(ev(EvKind::CastFire, 300, 5492));  // same timestamp, later event wins
  CHECK(s.lastOf({5492, 5494}) == 5492u);
  CHECK(s.lastCastMs(999) == 200u);
  s.reset();
  CHECK_FALSE(s.lastOf({5492, 5494}).has_value());
}
