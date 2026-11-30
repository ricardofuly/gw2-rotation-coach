#include <doctest/doctest.h>
#include "core/engine.hpp"
#include "fakes.hpp"

using namespace rc;

namespace {
Rotation base() {
  Rotation r;
  r.name = "t";
  r.pauseAfterMs = 3000;
  r.restartOn = {RestartOn::AfterPause};
  return r;
}
Event hit(uint32_t skill, uint64_t t, uint64_t target = 42) { return Event{EvKind::SkillHit, t, skill, 0, target}; }
}  // namespace

TEST_CASE("first hit of a skill counts as using it") {
  FakeSkills s;
  s.recharge = {{1, 10000}, {2, 10000}};
  Rotation r = base();
  r.opener = {{1}, {2}};
  RotationEngine e(r, s, {});
  e.onEvent(hit(1, 100));
  CHECK(e.current(200).queue[0] == 2);
}

TEST_CASE("repeated hits within half the recharge count once") {
  FakeSkills s;
  s.recharge = {{1, 10000}, {2, 10000}, {3, 10000}};
  Rotation r = base();
  r.opener = {{1}, {2}, {3}};
  RotationEngine e(r, s, {});
  for (uint64_t t : {100u, 1100u, 2100u, 4900u}) e.onEvent(hit(1, t));  // a well pulsing
  auto rec = e.current(5000);
  CHECK(rec.queue[0] == 2);
  CHECK_FALSE(rec.recentDeviation);
}

TEST_CASE("a hit after half the recharge counts as a new cast") {
  FakeSkills s;
  s.recharge = {{5, 8000}};
  Rotation r = base();
  r.priority = {{5}, {7}};
  RotationEngine e(r, s, {});
  e.onEvent(hit(5, 0));
  e.onEvent(hit(5, 4100));  // second cast (alacrity/charges) → cooldown restarts at 4100
  CHECK(e.current(9000).queue[0] == 7);
}

TEST_CASE("skill hits keep the fight active (no pause)") {
  FakeSkills s;
  Rotation r = base();
  r.priority = {{7}};
  RotationEngine e(r, s, {});
  e.onEvent(hit(999, 1000));  // any hit, even of a skill outside the rotation
  CHECK_FALSE(e.current(3999).paused);
  CHECK(e.current(4000).paused);
}

TEST_CASE("key press resolves a non-damaging skill in that slot") {
  FakeSkills s;
  s.recharge = {{100, 60000}, {1, 10000}};
  s.slots = {{100, "elite"}, {1, "weapon1"}};
  s.damaging = {1};
  Rotation r = base();
  r.opener = {{100}, {1}};
  RotationEngine e(r, s, {});
  CHECK(e.onSlotPress("elite", 0) == 100u);
  CHECK(e.current(100).queue[0] == 1);
}

TEST_CASE("key press for a damaging skill is ignored (damage confirms it)") {
  FakeSkills s;
  s.recharge = {{1, 10000}};
  s.slots = {{1, "weapon1"}};
  s.damaging = {1};
  Rotation r = base();
  r.opener = {{1}, {2}};
  RotationEngine e(r, s, {});
  CHECK_FALSE(e.onSlotPress("weapon1", 0).has_value());
  CHECK(e.current(100).queue[0] == 1);
}

TEST_CASE("key press for a skill still recharging is ignored") {
  FakeSkills s;
  s.recharge = {{100, 60000}};
  s.slots = {{100, "elite"}};
  Rotation r = base();
  r.priority = {{100}};
  RotationEngine e(r, s, {});
  CHECK(e.onSlotPress("elite", 0) == 100u);
  CHECK_FALSE(e.onSlotPress("elite", 500).has_value());
}

TEST_CASE("a skill seen dealing damage stops being resolved from keys") {
  FakeSkills s;
  s.recharge = {{100, 1000}};
  s.slots = {{100, "elite"}};
  Rotation r = base();
  r.priority = {{100}};
  RotationEngine e(r, s, {});
  e.onEvent(hit(100, 0));
  CHECK_FALSE(e.onSlotPress("elite", 5000).has_value());
}

TEST_CASE("same key toggles enter and leave shroud") {
  FakeSkills s;
  s.recharge = {{200, 0}};
  s.slots = {{200, "profession1"}, {201, "profession1"}};
  Rotation r = base();
  Condition inShroud{CondType::LastOf, 0, 0, {}, 0, {200, 201}, 200};
  r.priority = {{201, {inShroud}}, {200}};
  RotationEngine e(r, s, {});
  CHECK(e.onSlotPress("profession1", 0) == 200u);
  CHECK(e.onSlotPress("profession1", 1000) == 201u);
  CHECK(e.onSlotPress("profession1", 2000) == 200u);
}

TEST_CASE("weapon swap key switches the weapon set immediately") {
  FakeSkills s;
  Rotation r = base();
  r.priority = {{20, {Condition{CondType::WeaponSet, 2}}}, {10, {Condition{CondType::WeaponSet, 1}}}};
  RotationEngine e(r, s, {});
  CHECK(e.current(0).queue[0] == 10);
  CHECK_FALSE(e.onSlotPress("swap", 100).has_value());
  CHECK(e.current(200).queue[0] == 20);
  e.onSlotPress("swap", 300);
  CHECK(e.current(400).queue[0] == 10);
}

TEST_CASE("rotation slot override wins over the API slot") {
  FakeSkills s;
  s.slots = {{100, "utility"}};
  Rotation r = base();
  r.skills[100].slot = "utility2";
  r.priority = {{100}};
  RotationEngine e(r, s, {});
  CHECK(e.onSlotPress("utility2", 0) == 100u);
}

TEST_CASE("key press ignores a skill whose conditions fail and that the queue does not expect") {
  FakeSkills s;
  s.recharge = {{1, 10000}, {300, 8000}};
  s.slots = {{1, "weapon3"}, {300, "weapon3"}};  // spear 3 and a shroud skill share the key
  s.damaging = {1};
  Rotation r = base();
  Condition inShroud{CondType::LastOf, 0, 0, {}, 0, {200, 201}, 200};
  r.priority = {{300, {inShroud}}, {1}};
  RotationEngine e(r, s, {});
  CHECK_FALSE(e.onSlotPress("weapon3", 0).has_value());  // not in shroud → not Devouring Cut
  e.onEvent(Event{EvKind::CastFire, 100, 200});            // enter shroud
  CHECK(e.onSlotPress("weapon3", 200) == 300u);
}

TEST_CASE("swap hint when the next skill is on the other weapon set (from a rule condition)") {
  FakeSkills s;
  Rotation r = base();
  r.priority = {{20, {Condition{CondType::WeaponSet, 2}}}};
  RotationEngine e(r, s, {});
  auto rec = e.current(0);
  REQUIRE(rec.queue[0] == 20);
  CHECK(rec.needSwap);
  e.onSlotPress("swap", 100);
  CHECK_FALSE(e.current(200).needSwap);
}

TEST_CASE("learns which weapon set a weapon skill belongs to from its use") {
  FakeSkills s;
  s.slots = {{30, "weapon2"}};
  s.damaging = {30};
  Rotation r = base();
  r.priority = {{30}};
  RotationEngine e(r, s, {});
  e.onEvent(Event{EvKind::SkillHit, 0, 30, 0, 42});  // used while on set 1
  CHECK_FALSE(e.current(100).needSwap);
  e.onSlotPress("swap", 200);                         // now on set 2
  CHECK(e.current(300).needSwap);
}

TEST_CASE("no swap hint for skills whose weapon set is unknown or that are not weapon skills") {
  FakeSkills s;
  s.slots = {{40, "elite"}};
  Rotation r = base();
  r.priority = {{40}};
  RotationEngine e(r, s, {});
  e.onSlotPress("swap", 0);
  CHECK_FALSE(e.current(100).needSwap);
}
