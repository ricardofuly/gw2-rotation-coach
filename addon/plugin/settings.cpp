#include "settings.hpp"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sstream>

using nlohmann::json;

namespace rc::plugin {
namespace {
template <class T>
void get(const json& j, const char* key, T& out) {
  if (!j.is_object() || !j.contains(key)) return;
  const json& v = j.at(key);
  if constexpr (std::is_same_v<T, bool>) { if (v.is_boolean()) out = v.get<bool>(); }
  else if constexpr (std::is_same_v<T, std::string>) { if (v.is_string()) out = v.get<std::string>(); }
  else if constexpr (std::is_unsigned_v<T>) { if (v.is_number_unsigned()) out = v.get<T>(); }
  else { if (v.is_number()) out = v.get<T>(); }
}
}  // namespace

std::map<std::string, std::string> Settings::defaultSlotLabels() {
  return {{"weapon1", "1"},     {"weapon2", "2"},     {"weapon3", "3"},     {"weapon4", "4"},
          {"weapon5", "5"},     {"heal", "6"},        {"utility1", "7"},    {"utility2", "8"},
          {"utility3", "9"},    {"elite", "0"},       {"profession1", "F1"}, {"profession2", "F2"},
          {"profession3", "F3"}, {"profession4", "F4"}, {"profession5", "F5"}, {"swap", "`"}};
}

Settings loadSettings(const std::filesystem::path& file) {
  Settings s;
  std::ifstream f(file, std::ios::binary);
  if (!f) return s;
  std::stringstream ss;
  ss << f.rdbuf();
  json j = json::parse(ss.str(), nullptr, false);
  if (!j.is_object()) return s;
  get(j, "posX", s.posX); get(j, "posY", s.posY);
  get(j, "scale", s.scale); get(j, "opacity", s.opacity);
  get(j, "visible", s.visible); get(j, "hideOutOfCombat", s.hideOutOfCombat);
  get(j, "locked", s.locked); get(j, "debugEvents", s.debugEvents);
  get(j, "soundOnDeviation", s.soundOnDeviation);
  get(j, "reduceMotion", s.reduceMotion);
  get(j, "useGameBinds", s.useGameBinds);
  get(j, "language", s.language); get(j, "selectedRotation", s.selectedRotation);
  if (s.language != "en" && s.language != "pt-BR") s.language = "en";
  if (j.contains("slotLabels") && j["slotLabels"].is_object())
    for (const auto& [k, v] : j["slotLabels"].items())
      if (v.is_string() && s.slotLabels.count(k)) s.slotLabels[k] = v.get<std::string>().substr(0, 40);
  if (j.contains("engine")) {
    const json& e = j["engine"];
    get(e, "openerSkipWindow", s.engine.openerSkipWindow);
    get(e, "maxDeviations", s.engine.maxDeviations);
    get(e, "previewLength", s.engine.previewLength);
    get(e, "deviationFlashMs", s.engine.deviationFlashMs);
    get(e, "alacrityRate", s.engine.alacrityRate);
  }
  // Clamp to sane ranges.
  s.scale = std::clamp(s.scale, 0.5f, 3.0f);
  s.opacity = std::clamp(s.opacity, 0.1f, 1.0f);
  s.engine.previewLength = std::clamp(s.engine.previewLength, 1u, 8u);
  s.engine.maxDeviations = std::clamp(s.engine.maxDeviations, 1u, 20u);
  s.engine.openerSkipWindow = std::clamp(s.engine.openerSkipWindow, 0u, 10u);
  s.engine.alacrityRate = std::clamp(s.engine.alacrityRate, 0.0, 1.0);
  return s;
}

bool saveSettings(const Settings& s, const std::filesystem::path& file) {
  json j = {
      {"posX", s.posX}, {"posY", s.posY}, {"scale", s.scale}, {"opacity", s.opacity},
      {"visible", s.visible}, {"hideOutOfCombat", s.hideOutOfCombat}, {"locked", s.locked},
      {"debugEvents", s.debugEvents}, {"soundOnDeviation", s.soundOnDeviation}, {"reduceMotion", s.reduceMotion}, {"useGameBinds", s.useGameBinds},
      {"language", s.language}, {"selectedRotation", s.selectedRotation}, {"slotLabels", s.slotLabels},
      {"engine", {{"openerSkipWindow", s.engine.openerSkipWindow}, {"maxDeviations", s.engine.maxDeviations},
                  {"previewLength", s.engine.previewLength}, {"deviationFlashMs", s.engine.deviationFlashMs},
                  {"alacrityRate", s.engine.alacrityRate}}},
  };
  std::error_code ec;
  std::filesystem::create_directories(file.parent_path(), ec);
  std::ofstream f(file, std::ios::binary | std::ios::trunc);
  if (!f) return false;
  f << j.dump(2);
  return static_cast<bool>(f);
}

}  // namespace rc::plugin
