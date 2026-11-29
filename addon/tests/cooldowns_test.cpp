#include <doctest/doctest.h>
#include "core/cooldowns.hpp"
#include "core/player_state.hpp"
#include "fakes.hpp"

using namespace rc;

namespace {
struct Rig {
  FakeSkills skills;
  Rotation rot;
  PlayerState state;
  CooldownTracker cd;
  explicit Rig(double rate = 0.25) : cd(skills, rot, rate) { skills.recharge[1] = 10000; }
  void send(const Event& e) { state.onEvent(e); cd.onEvent(e, state); }
};
}  // namespace

TEST_CASE("cooldown starts on CastFire not on CastStart") {
  Rig r;
  r.send(ev(EvKind::CastStart, 0, 1));
  CHECK(r.cd.ready(1, 100));
  r.send(ev(EvKind::CastFire, 500, 1));
  CHECK_FALSE(r.cd.ready(1, 600));
  CHECK(r.cd.remainingMs(1, 500) == 10000);
  CHECK(r.cd.ready(1, 10500));
}

TEST_CASE("CastCancel does not start cooldown") {
  Rig r;
  r.send(ev(EvKind::CastStart, 0, 1));
  r.send(ev(EvKind::CastCancel, 300, 1));
  CHECK(r.cd.ready(1, 400));
}

TEST_CASE("skill without known recharge is always ready") {
  Rig r;
  r.send(ev(EvKind::CastFire, 0, 77));
  CHECK(r.cd.ready(77, 1));
  CHECK(r.cd.remainingMs(77, 1) == 0);
}

TEST_CASE("rotation override replaces API recharge") {
  FakeSkills skills;
  skills.recharge[1] = 10000;
  Rotation rot;
  rot.skills[1].rechargeMs = 4000;
  PlayerState st;
  CooldownTracker cd(skills, rot, 0.25);
  auto e = ev(EvKind::CastFire, 0, 1);
  st.onEvent(e);
  cd.onEvent(e, st);
  CHECK(cd.ready(1, 4000));
}

TEST_CASE("alacrity speeds recharge") {
  Rig r;
  r.send(ev(EvKind::BuffApply, 0, kAlacrity));
  r.send(ev(EvKind::CastFire, 0, 1));
  CHECK_FALSE(r.cd.ready(1, 7999));
  CHECK(r.cd.ready(1, 8000));
}

TEST_CASE("alacrity for part of the window") {
  Rig r;
  r.send(ev(EvKind::BuffApply, 0, kAlacrity));
  r.send(ev(EvKind::CastFire, 0, 1));
  r.send(ev(EvKind::BuffRemove, 4000, kAlacrity, 0));
  CHECK_FALSE(r.cd.ready(1, 8999));
  CHECK(r.cd.ready(1, 9000));
}

TEST_CASE("reset clears cooldowns") {
  Rig r;
  r.send(ev(EvKind::CastFire, 0, 1));
  r.cd.reset();
  CHECK(r.cd.ready(1, 1));
}
