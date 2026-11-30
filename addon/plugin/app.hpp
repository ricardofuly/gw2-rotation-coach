#pragma once
#include <atomic>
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
#include "clock_sync.hpp"
#include "game_binds.hpp"
#include "keys.hpp"
#include "worker.hpp"

namespace rc::plugin {

/// Path of `file` relative to `base`, as UTF-8 with forward slashes.
inline std::string relUtf8(const std::filesystem::path& file, const std::filesystem::path& base) {
  std::error_code ec;
  auto u = std::filesystem::relative(file, base, ec).generic_u8string();
  return std::string(u.begin(), u.end());
}

inline constexpr const char* kPublicBase = "https://gw2-rotation-coach.github.io/gw2-rotation-coach/";

/// Threads:
///  - render thread: render(), renderOptions(); the only thread that reads or writes settings_.
///  - ArcDPS callback thread: onCombat(); touches engine/adapter state under m_ and reads atomics only.
///  - Nexus input thread: toggleVisible() (atomic request only) and onWndProc() (key map + engine under m_).
///  - worker thread: disk/HTTP jobs; touches shared state only under m_ (never settings_).
class App {
 public:
  explicit App(AddonAPI_t* api);
  ~App();

  // ArcDPS thread. squad = EV_ARCDPS_COMBATEVENT_SQUAD_RAW (buffs, combat, weapon swap; ~2 s late);
  // local = EV_ARCDPS_COMBATEVENT_LOCAL_RAW (chatbox: damage, immediately). No realtime skill activations exist.
  void onCombat(const EvCombatData* data, bool squad);
  // Input thread. Reads (never blocks) key presses to detect skills that deal no damage.
  void onWndProc(unsigned msg, uint64_t wParam, int64_t lParam);
  void render();                            // RT_Render
  void renderOptions();                     // RT_OptionsRender
  void toggleVisible();

 private:
  void pollIdentity(uint64_t now);
  void refreshRotations();                         // posts to worker
  void activate(const StoredRotation& r);          // caller holds m_
  void saveSettingsNow();  // render thread (or after the worker stopped)
  void rebuildKeyMap();    // render thread: copies settings_.slotLabels into keyMap_
  void loadGameBinds();    // render thread: fills slot keys from the game/Nexus keybind file
  void* icon(uint32_t skill);
  std::string slotLabel(uint32_t skill) const;
  std::string clipboardText() const;
  void copyToClipboard(const std::string& text) const;

  AddonAPI_t* api_;
  std::filesystem::path dir_;
  std::filesystem::path settingsFile_;
  Settings settings_;  // render thread only
  std::string keysSource_;  // render thread only: where the keys came from
  const char* queueStatus_ = "statusNoSpec";  // render thread only: why the queue is (not) shown
  // Queue animation state (render thread only).
  struct Anim {
    uint32_t first = 0;             // queue[0] last frame
    void* firstTex = nullptr;
    uint64_t advanceAt = 0;         // queue moved on (pop + slide)
    uint32_t popped = 0;
    void* poppedTex = nullptr;
    uint64_t shakeAt = 0;           // deviation (shake + red ring)
    bool deviation = false;
  } anim_;
  std::atomic<bool> toggleRequested_{false};
  std::atomic<bool> debugEvents_{false};
  std::unique_ptr<SkillDb> skills_;
  std::unique_ptr<RotationStore> store_;

  mutable std::mutex m_;  // guards everything below
  ArcAdapter adapter_;
  std::unique_ptr<RotationEngine> engine_;
  std::vector<StoredRotation> available_;
  std::filesystem::path activeFile_;
  std::string selectedRotation_;     // synced into settings_ by the render thread
  rc::EngineConfig engineCfg_;       // copy of settings_.engine for engine rebuilds on the worker
  std::optional<SpecInfo> spec_;
  unsigned mapId_ = 0;
  bool inCombat_ = false;
  bool lastFlash_ = false;
  std::deque<std::string> debug_;
  KeyMap keyMap_;
  ClockSync clock_;  // ArcDPS time → timeGetTime()
  std::string status_;
  bool busy_ = false;

  Worker worker_;  // last: joined first on destruction
};

}  // namespace rc::plugin
