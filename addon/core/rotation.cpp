#include "core/rotation.hpp"

#include <algorithm>
#include <nlohmann/json.hpp>

namespace rc {
namespace {
using nlohmann::json;

struct ParseError { std::string msg; };

const json& req(const json& o, const char* key) {
  if (!o.is_object() || !o.contains(key)) throw ParseError{std::string("missing field \"") + key + "\""};
  return o.at(key);
}
uint32_t skillId(const json& v, const char* what) {
  if (!v.is_number_integer() || v.get<int64_t>() < 1 || v.get<int64_t>() > UINT32_MAX)
    throw ParseError{std::string(what) + " must be a positive integer"};
  return v.get<uint32_t>();
}
uint32_t nonNeg(const json& v, const char* what) {
  if (!v.is_number_integer() || v.get<int64_t>() < 0 || v.get<int64_t>() > UINT32_MAX)
    throw ParseError{std::string(what) + " must be a non-negative integer"};
  return v.get<uint32_t>();
}
std::string str(const json& o, const char* key, bool required) {
  if (!o.contains(key)) {
    if (required) throw ParseError{std::string("missing field \"") + key + "\""};
    return {};
  }
  if (!o.at(key).is_string()) throw ParseError{std::string("\"") + key + "\" must be text"};
  return o.at(key).get<std::string>();
}

Condition parseCondition(const json& c) {
  Condition out;
  const std::string type = str(c, "type", true);
  if (type == "weaponSet") {
    out.type = CondType::WeaponSet;
    out.set = static_cast<int>(nonNeg(req(c, "set"), "weaponSet.set"));
    if (out.set != 1 && out.set != 2) throw ParseError{"weaponSet.set must be 1 or 2"};
  } else if (type == "buff") {
    out.type = CondType::Buff;
    out.buff = skillId(req(c, "buff"), "buff.buff");
    const std::string op = str(c, "op", true);
    if (op == "present") out.op = BuffOp::Present;
    else if (op == "absent") out.op = BuffOp::Absent;
    else if (op == ">=") out.op = BuffOp::Gte;
    else if (op == "<=") out.op = BuffOp::Lte;
    else throw ParseError{"unknown buff op \"" + op + "\""};
    if (c.contains("stacks")) out.stacks = static_cast<int>(nonNeg(c.at("stacks"), "buff.stacks"));
  } else if (type == "lastOf") {
    out.type = CondType::LastOf;
    const json& skills = req(c, "skills");
    if (!skills.is_array() || skills.empty()) throw ParseError{"lastOf.skills must be a non-empty list"};
    for (const auto& s : skills) out.skills.push_back(skillId(s, "lastOf.skills"));
    out.is = skillId(req(c, "is"), "lastOf.is");
  } else if (type == "sinceCast") {
    out.type = CondType::SinceCast;
    out.skill = skillId(req(c, "skill"), "sinceCast.skill");
    out.minMs = nonNeg(req(c, "minMs"), "sinceCast.minMs");
  } else {
    throw ParseError{"unknown condition type \"" + type + "\""};
  }
  return out;
}

Rotation parse(const json& j) {
  if (!j.is_object()) throw ParseError{"rotation must be a JSON object"};
  const json& ver = req(j, "formatVersion");
  if (!ver.is_number_integer()) throw ParseError{"formatVersion must be a number"};
  if (ver.get<int64_t>() > kFormatVersion)
    throw ParseError{"Rotation was made with a newer version (formatVersion " + std::to_string(ver.get<int64_t>()) +
                     "). Update the addon."};
  if (ver.get<int64_t>() != kFormatVersion) throw ParseError{"unsupported formatVersion"};

  Rotation r;
  const json& meta = req(j, "meta");
  r.name = str(meta, "name", true);
  r.profession = str(meta, "profession", true);
  r.role = str(meta, "role", true);
  r.author = str(meta, "author", false);
  r.buildCode = str(meta, "buildCode", false);
  const json& spec = req(meta, "eliteSpec");
  if (!spec.is_null()) r.eliteSpec = skillId(spec, "meta.eliteSpec");

  if (j.contains("skills")) {
    if (!j.at("skills").is_object()) throw ParseError{"skills must be an object"};
    for (const auto& [key, val] : j.at("skills").items()) {
      uint32_t id = 0;
      try { id = static_cast<uint32_t>(std::stoul(key)); } catch (...) { throw ParseError{"skills key must be a skill ID"}; }
      SkillOverride o;
      if (val.contains("rechargeMs")) o.rechargeMs = nonNeg(val.at("rechargeMs"), "rechargeMs");
      o.slot = str(val, "slot", false);
      o.label = str(val, "label", false);
      r.skills[id] = o;
    }
  }

  const json& opener = req(j, "opener");
  if (!opener.is_array()) throw ParseError{"opener must be a list"};
  for (const auto& s : opener) {
    Step st;
    st.skill = skillId(req(s, "skill"), "opener.skill");
    st.note = str(s, "note", false);
    if (s.contains("optional")) {
      if (!s.at("optional").is_boolean()) throw ParseError{"opener.optional must be true/false"};
      st.optional = s.at("optional").get<bool>();
    }
    r.opener.push_back(std::move(st));
  }

  const json& priority = req(j, "priority");
  if (!priority.is_array()) throw ParseError{"priority must be a list"};
  for (const auto& p : priority) {
    Rule rule;
    rule.skill = skillId(req(p, "skill"), "priority.skill");
    rule.note = str(p, "note", false);
    if (p.contains("when")) {
      if (!p.at("when").is_array()) throw ParseError{"priority.when must be a list"};
      for (const auto& c : p.at("when")) rule.when.push_back(parseCondition(c));
    }
    r.priority.push_back(std::move(rule));
  }

  const json& phase = req(j, "phaseRules");
  r.pauseAfterMs = nonNeg(req(phase, "pauseAfterMs"), "phaseRules.pauseAfterMs");
  const json& restart = req(phase, "restartOpenerOn");
  if (!restart.is_array()) throw ParseError{"restartOpenerOn must be a list"};
  for (const auto& v : restart) {
    const std::string s = v.is_string() ? v.get<std::string>() : "";
    if (s == "newTarget") r.restartOn.push_back(RestartOn::NewTarget);
    else if (s == "afterPause") r.restartOn.push_back(RestartOn::AfterPause);
    else if (s == "exitCombat") r.restartOn.push_back(RestartOn::ExitCombat);
    else throw ParseError{"unknown restartOpenerOn value"};
  }
  return r;
}
}  // namespace

std::unordered_set<uint32_t> Rotation::allSkills() const {
  std::unordered_set<uint32_t> out;
  for (const auto& s : opener) out.insert(s.skill);
  for (const auto& p : priority) {
    out.insert(p.skill);
    for (const auto& c : p.when)
      if (c.type == CondType::LastOf) out.insert(c.skills.begin(), c.skills.end());
  }
  return out;
}

bool Rotation::restarts(RestartOn r) const {
  return std::find(restartOn.begin(), restartOn.end(), r) != restartOn.end();
}

Result<Rotation> parseRotation(std::string_view text) {
  json j = json::parse(text.begin(), text.end(), nullptr, false);
  if (j.is_discarded()) return std::string("Not valid JSON.");
  try {
    return parse(j);
  } catch (const ParseError& e) {
    return e.msg;
  } catch (const std::exception& e) {
    return std::string("Invalid rotation: ") + e.what();
  }
}

}  // namespace rc
