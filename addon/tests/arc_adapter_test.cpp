#include <doctest/doctest.h>
#include "arc_adapter.hpp"
#include "mumble_spec.hpp"

using namespace rc;
using namespace rc::plugin;

namespace {
ArcDPS::AgentShort self{nullptr, 100, 6, 56, 1, 0};
ArcDPS::AgentShort other{nullptr, 200, 1, 0, 0, 0};
ArcDPS::AgentShort boss{nullptr, 300, 0, 0, 0, 0};

ArcDPS::CombatEvent base(uint64_t t) {
  ArcDPS::CombatEvent e{};
  e.Time = t;
  return e;
}
ArcDPS::CombatEvent activation(uint64_t t, uint32_t skill, uint8_t actv) {
  auto e = base(t);
  e.SkillID = skill;
  e.IsActivation = actv;
  return e;
}
}  // namespace

TEST_CASE("activation start, fire, reset and cancel") {
  ArcAdapter a;
  auto r = a.translate(activation(10, 5, ArcDPS::ACTV_START), &self, nullptr);
  REQUIRE(r.size() == 1);
  CHECK(r[0].kind == EvKind::CastStart);
  CHECK(r[0].skillId == 5u);
  CHECK(r[0].timeMs == 10u);

  r = a.translate(activation(20, 5, ArcDPS::ACTV_CANCEL_FIRE), &self, nullptr);
  REQUIRE(r.size() == 1);
  CHECK(r[0].kind == EvKind::CastFire);

  a.translate(activation(30, 6, ArcDPS::ACTV_START), &self, nullptr);
  r = a.translate(activation(40, 6, ArcDPS::ACTV_RESET), &self, nullptr);
  REQUIRE(r.size() == 1);
  CHECK(r[0].kind == EvKind::CastFire);

  a.translate(activation(50, 7, ArcDPS::ACTV_START), &self, nullptr);
  r = a.translate(activation(60, 7, ArcDPS::ACTV_CANCEL_CANCEL), &self, nullptr);
  REQUIRE(r.size() == 1);
  CHECK(r[0].kind == EvKind::CastCancel);
}

TEST_CASE("unfinished start is fired when the next activation begins") {
  ArcAdapter a;
  a.translate(activation(10, 5, ArcDPS::ACTV_START), &self, nullptr);
  auto r = a.translate(activation(20, 6, ArcDPS::ACTV_START), &self, nullptr);
  REQUIRE(r.size() == 2);
  CHECK(r[0].kind == EvKind::CastFire);
  CHECK(r[0].skillId == 5u);
  CHECK(r[1].kind == EvKind::CastStart);
  CHECK(r[1].skillId == 6u);
}

TEST_CASE("weapon swap maps set ids") {
  ArcAdapter a;
  auto e = base(5);
  e.IsStatechange = ArcDPS::CBTS_WEAPSWAP;
  e.DestinationAgent = 5;
  auto r = a.translate(e, &self, nullptr);
  REQUIRE(r.size() == 1);
  CHECK(r[0].kind == EvKind::WeaponSwap);
  CHECK(r[0].value == 2);
  e.DestinationAgent = 4;
  CHECK(a.translate(e, &self, nullptr)[0].value == 1);
}

TEST_CASE("combat enter and exit") {
  ArcAdapter a;
  auto e = base(1);
  e.IsStatechange = ArcDPS::CBTS_ENTERCOMBAT;
  CHECK(a.translate(e, &self, nullptr)[0].kind == EvKind::CombatEnter);
  e.IsStatechange = ArcDPS::CBTS_EXITCOMBAT;
  CHECK(a.translate(e, &self, nullptr)[0].kind == EvKind::CombatExit);
}

TEST_CASE("buff apply on self and remove") {
  ArcAdapter a;
  auto e = base(1);
  e.SkillID = kAlacrity;
  e.Buff = 1;
  e.Value = 5000;  // duration
  auto r = a.translate(e, &other, &self);
  REQUIRE(r.size() == 1);
  CHECK(r[0].kind == EvKind::BuffApply);
  CHECK(r[0].skillId == kAlacrity);

  auto rm = base(2);
  rm.SkillID = kAlacrity;
  rm.Buff = 1;
  rm.IsBuffRemove = ArcDPS::CBTB_ALL;
  r = a.translate(rm, &self, &other);
  REQUIRE(r.size() == 1);
  CHECK(r[0].kind == EvKind::BuffRemove);
  CHECK(r[0].value == 0);
  rm.IsBuffRemove = ArcDPS::CBTB_SINGLE;
  CHECK(a.translate(rm, &self, &other)[0].value == 1);
}

TEST_CASE("buff statechanges from current ArcDPS (69/71/72)") {
  ArcAdapter a;
  auto e = base(1);
  e.IsStatechange = kCbtsBuffApply;
  e.SkillID = kAlacrity;
  e.Buff = 1;
  e.Value = 10000;
  auto r = a.translate(e, &other, &self);  // applied to me
  REQUIRE(r.size() == 1);
  CHECK(r[0].kind == EvKind::BuffApply);
  CHECK(r[0].skillId == kAlacrity);
  CHECK(a.translate(e, &self, &other).empty());  // I applied it to someone else

  e.IsStatechange = kCbtsBuffRemoveSingle;
  r = a.translate(e, &self, &other);  // removed from me
  REQUIRE(r.size() == 1);
  CHECK(r[0].kind == EvKind::BuffRemove);
  CHECK(r[0].value == 1);

  e.IsStatechange = kCbtsBuffRemoveAll;
  r = a.translate(e, &self, &other);
  REQUIRE(r.size() == 1);
  CHECK(r[0].value == 0);
}

TEST_CASE("local channel: direct damage to a foe is a skill hit") {
  ArcAdapter a;
  auto e = base(3);
  e.SkillID = 29705;
  e.Value = -5678;  // the chatbox channel reports damage as negative
  e.IFF = ArcDPS::IFF_FOE;
  auto r = a.translate(e, &self, &boss, Channel::Local);
  REQUIRE(r.size() == 1);
  CHECK(r[0].kind == EvKind::SkillHit);
  CHECK(r[0].skillId == 29705u);
  CHECK(r[0].targetId == 300u);
}

TEST_CASE("local channel: condition ticks are damage, not skill hits") {
  ArcAdapter a;
  auto c = base(4);
  c.SkillID = 736;
  c.Buff = 1;
  c.BuffDamage = 225;
  c.IFF = ArcDPS::IFF_FOE;
  auto r = a.translate(c, &self, &boss, Channel::Local);
  REQUIRE(r.size() == 1);
  CHECK(r[0].kind == EvKind::DamageToTarget);
}

TEST_CASE("squad channel ignores damage (it arrives late; local has it first)") {
  ArcAdapter a;
  auto e = base(3);
  e.SkillID = 29705;
  e.Value = 5678;
  e.IFF = ArcDPS::IFF_FOE;
  CHECK(a.translate(e, &self, &boss, Channel::Squad).empty());
}

TEST_CASE("local channel ignores buffs (squad has them)") {
  ArcAdapter a;
  auto e = base(1);
  e.IsStatechange = kCbtsBuffApply;
  e.SkillID = kAlacrity;
  e.Buff = 1;
  e.Value = 10000;
  CHECK(a.translate(e, &other, &self, Channel::Local).empty());
}

TEST_CASE("ignores events from other agents") {
  ArcAdapter a;
  CHECK(a.translate(activation(1, 5, ArcDPS::ACTV_START), &other, nullptr).empty());
  auto e = base(2);
  e.Value = -99;
  e.IFF = ArcDPS::IFF_FOE;
  CHECK(a.translate(e, &other, &boss, Channel::Local).empty());
  CHECK(a.translate(e, nullptr, nullptr, Channel::Local).empty());
}

TEST_CASE("readSpec maps profession number to name") {
  Mumble::Identity id{};
  id.Profession = Mumble::EProfession::Elementalist;
  id.Specialization = 56;
  auto s = readSpec(&id);
  REQUIRE(s);
  CHECK(s->profession == "Elementalist");
  CHECK(s->eliteSpec == 56u);
}

TEST_CASE("core spec yields empty eliteSpec") {
  Mumble::Identity id{};
  id.Profession = Mumble::EProfession::Elementalist;
  id.Specialization = 31;  // Fire (core)
  auto s = readSpec(&id);
  REQUIRE(s);
  CHECK_FALSE(s->eliteSpec.has_value());
  CHECK_FALSE(readSpec(nullptr).has_value());
  Mumble::Identity none{};
  CHECK_FALSE(readSpec(&none).has_value());
}

TEST_CASE("local channel: entering and leaving combat") {
  ArcAdapter a;
  auto e = base(1);
  e.IsStatechange = ArcDPS::CBTS_ENTERCOMBAT;
  auto r = a.translate(e, &self, nullptr, Channel::Local);
  REQUIRE(r.size() == 1);
  CHECK(r[0].kind == EvKind::CombatEnter);
  e.IsStatechange = ArcDPS::CBTS_EXITCOMBAT;
  r = a.translate(e, &self, nullptr, Channel::Local);
  REQUIRE(r.size() == 1);
  CHECK(r[0].kind == EvKind::CombatExit);
  CHECK(a.translate(e, &other, nullptr, Channel::Local).empty());
}
