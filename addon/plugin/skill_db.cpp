#include "skill_db.hpp"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;
using nlohmann::json;

namespace rc::plugin {
namespace {
std::string strField(const json& o, const char* key) {
  if (!o.is_object() || !o.contains(key) || !o.at(key).is_string()) return {};
  return o.at(key).get<std::string>();
}

/// GW2 API slot ("Weapon_1", "Heal", "Profession_2"...) → settings slot key. Utility slots are ambiguous → empty.
std::string mapSlot(const std::string& api) {
  if (api.rfind("Weapon_", 0) == 0) return "weapon" + api.substr(7);
  if (api.rfind("Profession_", 0) == 0) return "profession" + api.substr(11);
  if (api == "Heal") return "heal";
  if (api == "Elite") return "elite";
  return {};
}
}  // namespace


SkillDb::SkillDb(fs::path cacheDir, HttpGet get) : file_(cacheDir / "skills_v2.json"), get_(std::move(get)) {
  std::error_code ec;
  fs::create_directories(cacheDir, ec);
  load();
}

void SkillDb::load() {
  std::ifstream f(file_, std::ios::binary);
  if (!f) return;
  std::stringstream ss;
  ss << f.rdbuf();
  auto j = json::parse(ss.str(), nullptr, false);
  if (!j.is_object()) return;
  std::lock_guard lock(mutex_);
  for (const auto& [key, v] : j.items()) {
    if (!v.is_object()) continue;
    Info i;
    i.name = strField(v, "name");
    i.icon = strField(v, "icon");
    i.slot = strField(v, "slot");
    i.damage = v.contains("damage") && v["damage"].is_boolean() && v["damage"].get<bool>();
    if (v.contains("rechargeMs") && v["rechargeMs"].is_number_unsigned()) i.rechargeMs = v["rechargeMs"].get<uint32_t>();
    try { skills_[static_cast<uint32_t>(std::stoul(key))] = i; } catch (...) {}
  }
}

void SkillDb::save() const {
  json j = json::object();
  {
    std::lock_guard lock(mutex_);
    for (const auto& [id, i] : skills_) {
      json v = {{"name", i.name}, {"icon", i.icon}, {"slot", i.slot}, {"damage", i.damage}};
      if (i.rechargeMs) v["rechargeMs"] = *i.rechargeMs;
      j[std::to_string(id)] = v;
    }
  }
  std::ofstream(file_, std::ios::binary | std::ios::trunc) << j.dump();
}

void SkillDb::ensure(const std::unordered_set<uint32_t>& ids) {
  std::vector<uint32_t> missing;
  {
    std::lock_guard lock(mutex_);
    for (uint32_t id : ids)
      if (!skills_.count(id)) missing.push_back(id);
  }
  if (missing.empty()) return;
  std::sort(missing.begin(), missing.end());
  bool changed = false;
  for (size_t i = 0; i < missing.size(); i += 200) {
    std::string url = "https://api.guildwars2.com/v2/skills?ids=";
    for (size_t k = i; k < std::min(missing.size(), i + 200); ++k) url += (k > i ? "," : "") + std::to_string(missing[k]);
    auto body = get_(url);
    if (!body) continue;
    auto arr = json::parse(*body, nullptr, false);
    if (!arr.is_array()) continue;
    std::lock_guard lock(mutex_);
    for (const auto& s : arr) {
      if (!s.is_object() || !s.contains("id") || !s["id"].is_number_unsigned()) continue;
      Info info;
      info.name = strField(s, "name");
      info.icon = strField(s, "icon");
      info.slot = mapSlot(strField(s, "slot"));
      if (s.contains("facts") && s["facts"].is_array())
        for (const auto& f : s["facts"])
          if (strField(f, "type") == "Damage") info.damage = true;
          else if (strField(f, "type") == "Recharge" && f.contains("value") && f["value"].is_number())
            info.rechargeMs = static_cast<uint32_t>(f["value"].get<double>() * 1000.0);
      skills_[s["id"].get<uint32_t>()] = std::move(info);
      changed = true;
    }
  }
  if (changed) save();
}

std::optional<uint32_t> SkillDb::baseRechargeMs(uint32_t skill) const {
  std::lock_guard lock(mutex_);
  auto it = skills_.find(skill);
  return it == skills_.end() ? std::nullopt : it->second.rechargeMs;
}

std::string SkillDb::iconUrl(uint32_t skill) const {
  std::lock_guard lock(mutex_);
  auto it = skills_.find(skill);
  return it == skills_.end() ? std::string() : it->second.icon;
}

std::string SkillDb::shortName(uint32_t skill) const {
  std::lock_guard lock(mutex_);
  auto it = skills_.find(skill);
  if (it == skills_.end() || it->second.name.empty()) return "#" + std::to_string(skill);
  return it->second.name;
}

}  // namespace rc::plugin

namespace rc::plugin {
bool SkillDb::dealsDamage(uint32_t skill) const {
  std::lock_guard lock(mutex_);
  auto it = skills_.find(skill);
  return it != skills_.end() && it->second.damage;
}

std::string SkillDb::slot(uint32_t skill) const {
  std::lock_guard lock(mutex_);
  auto it = skills_.find(skill);
  return it == skills_.end() ? std::string() : it->second.slot;
}
}  // namespace rc::plugin
