#include <doctest/doctest.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include "i18n.hpp"
#include "settings.hpp"

using namespace rc::plugin;
namespace fs = std::filesystem;

static fs::path tempFile() {
  auto dir = fs::temp_directory_path() / ("rc_settings_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  fs::create_directories(dir);
  return dir / "settings.json";
}

TEST_CASE("settings round-trip") {
  auto file = tempFile();
  Settings s;
  s.posX = 120;
  s.posY = 340;
  s.scale = 1.5f;
  s.opacity = 0.7f;
  s.hideOutOfCombat = false;
  s.locked = true;
  s.soundOnDeviation = true;
  s.debugEvents = true;
  s.reduceMotion = true;
  s.useGameBinds = false;
  s.language = "pt-BR";
  s.selectedRotation = "community/elementalist/weaver/a.json";
  s.slotLabels["weapon1"] = "1";
  s.slotLabels["profession1"] = "F1";
  s.engine.maxDeviations = 5;
  s.engine.alacrityRate = 0.3;
  REQUIRE(saveSettings(s, file));
  Settings l = loadSettings(file);
  CHECK(l.posX == 120);
  CHECK(l.posY == 340);
  CHECK(l.scale == doctest::Approx(1.5f));
  CHECK(l.opacity == doctest::Approx(0.7f));
  CHECK_FALSE(l.hideOutOfCombat);
  CHECK(l.locked);
  CHECK(l.soundOnDeviation);
  CHECK(l.debugEvents);
  CHECK(l.reduceMotion);
  CHECK_FALSE(l.useGameBinds);
  CHECK(l.language == "pt-BR");
  CHECK(l.selectedRotation == s.selectedRotation);
  CHECK(l.slotLabels.at("profession1") == "F1");
  CHECK(l.engine.maxDeviations == 5);
  CHECK(l.engine.alacrityRate == doctest::Approx(0.3));
}

TEST_CASE("corrupted settings falls back to defaults") {
  auto file = tempFile();
  std::ofstream(file) << "{broken";
  Settings l = loadSettings(file);
  CHECK(l.scale == doctest::Approx(1.0f));
  CHECK(l.engine.previewLength == 4);
  CHECK(l.slotLabels.at("weapon1") == "1");  // defaults include standard key labels
  CHECK(l.slotLabels.at("swap") == "`");     // GW2 default weapon swap key
  Settings missing = loadSettings(file.parent_path() / "nope.json");
  CHECK(missing.language == "en");
  CHECK(missing.useGameBinds);  // on by default
  std::ofstream(file, std::ios::trunc) << R"({"scale":"big","engine":{"previewLength":-3}})";
  Settings typed = loadSettings(file);
  CHECK(typed.scale == doctest::Approx(1.0f));
  CHECK(typed.engine.previewLength == 4);
}

TEST_CASE("en and pt-BR tables have same keys") {
  CHECK(i18nKeys("en") == i18nKeys("pt-BR"));
  CHECK_FALSE(i18nKeys("en").empty());
  setLanguage("pt-BR");
  CHECK(std::string(tr("importClipboard")) != std::string(tr("unknown-key-xyz")));
  setLanguage("en");
  CHECK(std::string(tr("importClipboard")) == "Import from clipboard");
}
