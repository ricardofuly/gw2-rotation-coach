#pragma once
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
#include "arc_adapter.hpp"
#include "core/engine.hpp"
#include "mumble_spec.hpp"
#include "nexus/Nexus.h"
#include "rotation_store.hpp"
#include "settings.hpp"
#include "skill_db.hpp"

namespace rc::plugin {

/// Path of `file` relative to `base`, as UTF-8 with forward slashes.
inline std::string relUtf8(const std::filesystem::path& file, const std::filesystem::path& base) {
  std::error_code ec;
  auto u = std::filesystem::relative(file, base, ec).generic_u8string();
  return std::string(u.begin(), u.end());
}

inline constexpr const char* kPublicBase = "https://gw2-rotation-coach.github.io/gw2-rotation-coach/";

/// Runs blocking jobs (disk, HTTP) off the game's threads.
class Worker {
 public:
  Worker();
  ~Worker();
  void post(std::function<void()> job);

 private:
  std::mutex m_;
  std::condition_variable cv_;
  std::deque<std::function<void()>> jobs_;
  bool stop_ = false;
  std::thread thread_;
};

class App {
 public:
  explicit App(AddonAPI_t* api);
  ~App();

  void onCombat(const EvCombatData* data);  // ArcDPS thread
  void render();                            // RT_Render
  void renderOptions();                     // RT_OptionsRender
  void toggleVisible();

 private:
  void pollIdentity(uint64_t now);
  void refreshRotations();                         // posts to worker
  void activate(const StoredRotation& r);          // caller holds m_
  void saveSettingsNow();
  void* icon(uint32_t skill);
  std::string slotLabel(uint32_t skill) const;
  std::string clipboardText() const;

  AddonAPI_t* api_;
  std::filesystem::path dir_;
  std::filesystem::path settingsFile_;
  Settings settings_;
  std::unique_ptr<SkillDb> skills_;
  std::unique_ptr<RotationStore> store_;

  mutable std::mutex m_;  // guards everything below
  ArcAdapter adapter_;
  std::unique_ptr<RotationEngine> engine_;
  std::vector<StoredRotation> available_;
  std::filesystem::path activeFile_;
  std::optional<SpecInfo> spec_;
  unsigned mapId_ = 0;
  bool inCombat_ = false;
  bool lastFlash_ = false;
  std::deque<std::string> debug_;
  std::string status_;
  bool busy_ = false;

  Worker worker_;  // last: joined first on destruction
};

}  // namespace rc::plugin
