#pragma once
#include <filesystem>
#include <map>
#include <string>
#include "core/engine.hpp"

namespace rc::plugin {

struct Settings {
  float posX = 600, posY = 600;
  float scale = 1.0f, opacity = 1.0f;
  bool visible = true;
  bool hideOutOfCombat = true;
  bool locked = false;
  bool debugEvents = false;
  bool soundOnDeviation = false;
  bool useGameBinds = true;               // read skill keys from the game/Nexus keybind file at load
  bool reduceMotion = false;              // static queue: no pulse, slide, pop or shake
  std::string language = "en";            // "en" | "pt-BR"
  std::string selectedRotation;           // path relative to the rotations folder
  std::map<std::string, std::string> slotLabels = defaultSlotLabels();  // slot → key text shown under the icon
  rc::EngineConfig engine;

  static std::map<std::string, std::string> defaultSlotLabels();
};

Settings loadSettings(const std::filesystem::path& file);  // missing/corrupted → defaults
bool saveSettings(const Settings& s, const std::filesystem::path& file);

}  // namespace rc::plugin
