#pragma once
#include <string>
#include <unordered_map>
#include <unordered_set>
#include "core/events.hpp"
#include "core/rotation.hpp"

struct FakeSkills : rc::SkillInfoProvider {
  std::unordered_map<uint32_t, uint32_t> recharge;
  std::unordered_map<uint32_t, std::string> slots;
  std::unordered_set<uint32_t> damaging;
  std::string slot(uint32_t skill) const override {
    auto it = slots.find(skill);
    return it == slots.end() ? std::string() : it->second;
  }
  bool dealsDamage(uint32_t skill) const override { return damaging.count(skill) > 0; }
  std::optional<uint32_t> baseRechargeMs(uint32_t skill) const override {
    auto it = recharge.find(skill);
    if (it == recharge.end()) return std::nullopt;
    return it->second;
  }
};

inline rc::Event ev(rc::EvKind k, uint64_t t, uint32_t skill = 0, int32_t value = 0, uint64_t target = 0) {
  return rc::Event{k, t, skill, value, target};
}
