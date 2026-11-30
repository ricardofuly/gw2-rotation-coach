#include <doctest/doctest.h>
#include "core/engine.hpp"
#include "fakes.hpp"

using namespace rc;

namespace {
FakeSkills skills() {
  FakeSkills s;
  for (uint32_t id : {1u, 2u, 3u, 4u}) s.recharge[id] = 10000;
  s.recharge[5] = 8000;
  s.recharge[6] = 3000;
  return s;  // 7 has no recharge (filler / auto-attack)
}

Rotation rotation() {
  Rotation r;
  r.name = "t";
  r.opener = {{1}, {2}, {3}, {4}};
  r.priority = {{5}, {6}, {7}};
  r.pauseAfterMs = 3000;
  r.restartOn = {RestartOn::AfterPause, RestartOn::NewTarget};
  return r;
}

struct Rig {
  FakeSkills info = skills();
  RotationEngine eng;
  explicit Rig(Rotation r = rotation()) : eng(std::move(r), info, EngineConfig{}) {}
  void cast(uint32_t s, uint64_t t) { eng.onEvent(ev(EvKind::CastStart, t, s)); eng.onEvent(ev(EvKind::CastFire, t, s)); }
  Recommendation at(uint64_t t) const { return eng.current(t); }
};
}  // namespace

TEST_CASE("follows opener step by step") {
  Rig r;
  CHECK(r.at(0).queue[0] == 1);
  r.cast(1, 100);
  auto rec = r.at(200);
  CHECK(rec.mode == Mode::Opener);
  CHECK(rec.queue[0] == 2);
  CHECK(rec.queue[1] == 3);
}

TEST_CASE("skips ahead within window") {
  Rig r;
  r.cast(1, 0);
  r.cast(3, 1000);  // skipped 2 (window 2)
  auto rec = r.at(1100);
  CHECK(rec.queue[0] == 4);
  CHECK_FALSE(rec.recentDeviation);
}

TEST_CASE("out-of-window rotation skill counts as deviation and flashes") {
  Rig r;
  r.cast(4, 1000);  // would skip 3 steps
  CHECK(r.at(1100).recentDeviation);
  CHECK_FALSE(r.at(1900).recentDeviation);
  CHECK(r.at(1900).queue[0] == 1);
}

TEST_CASE("switches to priority after maxDeviations") {
  Rig r;
  r.cast(5, 0);
  r.cast(6, 1000);
  CHECK(r.at(1100).mode == Mode::Opener);
  r.cast(4, 2000);
  CHECK(r.at(2100).mode == Mode::Priority);
}

TEST_CASE("switches to priority at end of opener") {
  Rig r;
  for (uint32_t s : {1u, 2u, 3u, 4u}) r.cast(s, s * 1000);
  auto rec = r.at(5000);
  CHECK(rec.mode == Mode::Priority);
  CHECK(rec.queue[0] == 5);
}

TEST_CASE("ignores skills not in rotation") {
  Rig r;
  for (int i = 0; i < 5; ++i) r.cast(999, i * 100);
  auto rec = r.at(600);
  CHECK(rec.mode == Mode::Opener);
  CHECK(rec.queue[0] == 1);
  CHECK_FALSE(rec.recentDeviation);
}

TEST_CASE("filler without recharge does not count as deviation during opener") {
  Rig r;
  for (int i = 0; i < 5; ++i) r.cast(7, i * 100);
  auto rec = r.at(500);
  CHECK(rec.mode == Mode::Opener);
  CHECK_FALSE(rec.recentDeviation);
}

TEST_CASE("cancelled cast does not advance opener") {
  Rig r;
  r.eng.onEvent(ev(EvKind::CastStart, 0, 1));
  r.eng.onEvent(ev(EvKind::CastCancel, 200, 1));
  CHECK(r.at(300).queue[0] == 1);
}

TEST_CASE("priority picks first ready rule respecting conditions") {
  Rotation rot;
  rot.priority = {
      {20, {Condition{CondType::Buff, 0, 740, BuffOp::Gte, 5}}},
      {21, {Condition{CondType::WeaponSet, 2}}},
      {22, {Condition{CondType::LastOf, 0, 0, {}, 0, {30, 31}, 31}}},
      {23, {Condition{CondType::SinceCast, 0, 0, {}, 0, {}, 0, 23, 5000}}},
      {24},
  };
  Rig r(rot);
  CHECK(r.at(0).mode == Mode::Priority);
  CHECK(r.at(0).queue[0] == 23);
  r.cast(23, 0);
  CHECK(r.at(100).queue[0] == 24);
  r.cast(31, 200);
  CHECK(r.at(300).queue[0] == 22);
  r.eng.onEvent(ev(EvKind::WeaponSwap, 400, 0, 2));
  CHECK(r.at(500).queue[0] == 21);
  for (int i = 0; i < 5; ++i) r.eng.onEvent(ev(EvKind::BuffApply, 600, 740));
  CHECK(r.at(700).queue[0] == 20);
  CHECK(r.at(6000).queue[0] == 20);
}

TEST_CASE("when nothing ready, shows soonest") {
  Rotation rot;
  rot.priority = {{5}, {6}};
  Rig r(rot);
  r.cast(5, 0);
  r.cast(6, 0);
  CHECK(r.at(1000).queue[0] == 6);
}

TEST_CASE("preview has previewLength entries and no skill on cooldown repeats") {
  Rotation rot;
  rot.priority = {{5}, {6}, {7}};
  Rig r(rot);
  auto q = r.at(0).queue;
  REQUIRE(q.size() == 4);
  CHECK(q == std::vector<uint32_t>{5, 6, 7, 7});
}

TEST_CASE("opener preview continues into priority") {
  Rig r;
  for (uint32_t s : {1u, 2u, 3u}) r.cast(s, s * 1000);
  auto q = r.at(3500).queue;
  REQUIRE(q.size() == 4);
  CHECK(q[0] == 4);
  CHECK(q[1] == 5);
}

TEST_CASE("pauses after pauseAfterMs without damage") {
  Rig r;
  r.eng.onEvent(ev(EvKind::DamageToTarget, 1000, 0, 0, 42));
  CHECK_FALSE(r.at(3999).paused);
  CHECK(r.at(4000).paused);
  r.eng.tick(4000);
  CHECK(r.at(4000).paused);
}

TEST_CASE("restarts opener after pause") {
  Rig r;
  r.eng.onEvent(ev(EvKind::DamageToTarget, 1000, 0, 0, 42));
  r.cast(1, 1000);
  r.cast(2, 2000);
  r.eng.onEvent(ev(EvKind::DamageToTarget, 2000, 0, 0, 42));
  CHECK(r.at(2100).queue[0] == 3);
  r.eng.onEvent(ev(EvKind::DamageToTarget, 10000, 0, 0, 42));
  auto rec = r.at(10000);
  CHECK_FALSE(rec.paused);
  CHECK(rec.mode == Mode::Opener);
  CHECK(rec.queue[0] == 1);
}

TEST_CASE("restarts opener on new target") {
  Rig r;
  r.eng.onEvent(ev(EvKind::DamageToTarget, 0, 0, 0, 42));
  r.cast(1, 100);
  r.eng.onEvent(ev(EvKind::DamageToTarget, 200, 0, 0, 42));
  CHECK(r.at(300).queue[0] == 2);
  r.eng.onEvent(ev(EvKind::DamageToTarget, 2000, 0, 0, 77));  // 42 quiet for 1.8 s
  CHECK(r.at(2100).queue[0] == 1);
}

TEST_CASE("combat exit and map change reset cleanly") {
  Rotation rot = rotation();
  rot.restartOn.push_back(RestartOn::ExitCombat);
  Rig r(rot);
  r.cast(1, 0);
  r.cast(2, 1000);
  r.eng.onEvent(ev(EvKind::CombatExit, 2000));
  CHECK(r.at(2100).queue[0] == 1);

  Rig m;
  m.cast(1, 0);
  m.cast(2, 1000);
  m.eng.onEvent(ev(EvKind::MapChange, 2000));
  auto rec = m.at(2100);
  CHECK(rec.queue[0] == 1);
  CHECK(rec.mode == Mode::Opener);
  CHECK_FALSE(rec.paused);
}

TEST_CASE("priority deviation flashes briefly") {
  Rotation rot;
  rot.priority = {{5}, {6}};
  Rig r(rot);
  r.cast(6, 0);  // recommended was 5
  CHECK(r.at(100).recentDeviation);
  CHECK(r.at(100).mode == Mode::Priority);
}

TEST_CASE("alternating hits on two foes do not restart the opener") {
  Rig r;
  r.eng.onEvent(ev(EvKind::DamageToTarget, 0, 0, 0, 42));
  r.cast(1, 100);
  for (uint64_t t = 200; t < 1400; t += 200) r.eng.onEvent(ev(EvKind::DamageToTarget, t, 0, 0, (t / 200) % 2 ? 77 : 42));
  CHECK(r.at(1500).queue[0] == 2);
}

TEST_CASE("switching to a new foe after the old one went quiet restarts the opener") {
  Rig r;
  r.eng.onEvent(ev(EvKind::DamageToTarget, 0, 0, 0, 42));
  r.cast(1, 100);
  r.eng.onEvent(ev(EvKind::DamageToTarget, 1000, 0, 0, 42));
  r.eng.onEvent(ev(EvKind::DamageToTarget, 2600, 0, 0, 77));  // 42 silent for 1.6 s (< pause)
  CHECK(r.at(2700).queue[0] == 1);
}

TEST_CASE("after a pause the first cast restarts the opener and counts as step one") {
  Rig r;
  r.eng.onEvent(ev(EvKind::DamageToTarget, 1000, 0, 0, 42));
  r.cast(1, 1000);
  r.cast(2, 2000);
  r.cast(1, 20000);  // back from downtime: cast arrives before its damage
  r.eng.onEvent(ev(EvKind::DamageToTarget, 20100, 0, 0, 42));
  auto rec = r.at(20200);
  CHECK(rec.mode == Mode::Opener);
  CHECK(rec.queue[0] == 2);
  CHECK_FALSE(rec.recentDeviation);
}

TEST_CASE("recommendation reports how long each queued skill still recharges") {
  Rotation rot;
  rot.priority = {{5}, {7}};
  Rig r(rot);
  r.cast(5, 0);
  auto rec = r.at(1000);
  REQUIRE(rec.readyInMs.size() == rec.queue.size());
  CHECK(rec.queue[0] == 7);
  CHECK(rec.readyInMs[0] == 0);
  for (size_t i = 0; i < rec.queue.size(); ++i)
    if (rec.queue[i] == 5) CHECK(rec.readyInMs[i] == 7000);
}

TEST_CASE("recommendation reports opener progress") {
  Rig r;
  auto rec = r.at(0);
  CHECK(rec.openerDone == 0);
  CHECK(rec.openerTotal == 4);
  r.cast(1, 100);
  r.cast(2, 200);
  CHECK(r.at(300).openerDone == 2);
}
