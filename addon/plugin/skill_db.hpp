#pragma once
#include <filesystem>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include "core/events.hpp"
#include "http.hpp"

namespace rc::plugin {

/// Skill names, icons and base recharge from the GW2 API, cached in <cache>/skills.json. Thread-safe.
class SkillDb : public SkillInfoProvider {
 public:
  SkillDb(std::filesystem::path cacheDir, HttpGet get);
  void ensure(const std::unordered_set<uint32_t>& ids);  // blocking; call from a worker thread
  std::optional<uint32_t> baseRechargeMs(uint32_t skill) const override;
  std::string iconUrl(uint32_t skill) const;
  std::string shortName(uint32_t skill) const;
  std::string slot(uint32_t skill) const override;  // "weapon1"…"profession5", "heal", "elite"; empty if unknown/utility
  bool dealsDamage(uint32_t skill) const override;   // API lists a "Damage" fact

 private:
  struct Info { std::string name, icon, slot; std::optional<uint32_t> rechargeMs; bool damage = false; };
  void load();
  void save() const;

  std::filesystem::path file_;
  HttpGet get_;
  mutable std::mutex mutex_;
  std::unordered_map<uint32_t, Info> skills_;
};

}  // namespace rc::plugin
