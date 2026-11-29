#include "app.hpp"

#include <windows.h>
#include <mmsystem.h>

#include <cstdio>
#include "core/rotation.hpp"
#include "i18n.hpp"
#include "mumble/Mumble.h"

namespace fs = std::filesystem;

namespace rc::plugin {

// ---------------- Worker ----------------
Worker::Worker() {
  thread_ = std::thread([this] {
    for (;;) {
      std::function<void()> job;
      {
        std::unique_lock lock(m_);
        cv_.wait(lock, [this] { return stop_ || !jobs_.empty(); });
        if (stop_) return;
        job = std::move(jobs_.front());
        jobs_.pop_front();
      }
      job();
    }
  });
}
Worker::~Worker() {
  {
    std::lock_guard lock(m_);
    stop_ = true;
  }
  cv_.notify_all();
  if (thread_.joinable()) thread_.join();
}
void Worker::post(std::function<void()> job) {
  {
    std::lock_guard lock(m_);
    jobs_.push_back(std::move(job));
  }
  cv_.notify_one();
}

// ---------------- App ----------------
namespace {
const char* kindName(EvKind k) {
  switch (k) {
    case EvKind::CastStart: return "CastStart";
    case EvKind::CastFire: return "CastFire";
    case EvKind::CastCancel: return "CastCancel";
    case EvKind::WeaponSwap: return "WeaponSwap";
    case EvKind::BuffApply: return "BuffApply";
    case EvKind::BuffRemove: return "BuffRemove";
    case EvKind::CombatEnter: return "CombatEnter";
    case EvKind::CombatExit: return "CombatExit";
    case EvKind::DamageToTarget: return "Damage";
    case EvKind::MapChange: return "MapChange";
  }
  return "?";
}
}  // namespace

App::App(AddonAPI_t* api) : api_(api) {
  const char* d = api->Paths_GetAddonDirectory("RotationCoach");
  dir_ = fs::path(reinterpret_cast<const char8_t*>(d ? d : "RotationCoach"));
  std::error_code ec;
  fs::create_directories(dir_, ec);
  settingsFile_ = dir_ / "settings.json";
  settings_ = loadSettings(settingsFile_);
  setLanguage(settings_.language);
  skills_ = std::make_unique<SkillDb>(dir_ / "cache", winHttpGet);
  store_ = std::make_unique<RotationStore>(dir_ / "rotations", winHttpGet);
}

App::~App() { saveSettingsNow(); }

void App::saveSettingsNow() { saveSettings(settings_, settingsFile_); }

void App::toggleVisible() {
  settings_.visible = !settings_.visible;
  saveSettingsNow();
}

void App::onCombat(const EvCombatData* data) {
  if (!data || !data->ev) return;  // ev == nullptr → agent update
  std::lock_guard lock(m_);
  for (const Event& e : adapter_.translate(*data->ev, data->src, data->dst)) {
    if (e.kind == EvKind::CombatEnter) inCombat_ = true;
    if (e.kind == EvKind::CombatExit) inCombat_ = false;
    if (engine_) engine_->onEvent(e);
    if (settings_.debugEvents && e.kind != EvKind::DamageToTarget) {
      char line[160];
      std::snprintf(line, sizeof line, "%llu %s skill=%u value=%d", static_cast<unsigned long long>(e.timeMs),
                    kindName(e.kind), e.skillId, e.value);
      debug_.push_front(line);
      if (debug_.size() > 30) debug_.pop_back();
    }
  }
}

void App::activate(const StoredRotation& r) {
  engine_ = std::make_unique<RotationEngine>(r.rotation, *skills_, settings_.engine);
  activeFile_ = r.file;
  settings_.selectedRotation = relUtf8(r.file, store_->dir());
  auto ids = r.rotation.allSkills();
  worker_.post([this, ids] { skills_->ensure(ids); });
}

void App::refreshRotations() {
  std::optional<SpecInfo> spec;
  {
    std::lock_guard lock(m_);
    spec = spec_;
  }
  if (!spec) return;
  worker_.post([this, spec] {
    auto list = store_->forSpec(spec->profession, spec->eliteSpec);
    std::lock_guard lock(m_);
    if (spec_ != spec) return;  // spec changed meanwhile; a newer refresh is queued
    available_ = std::move(list);
    const StoredRotation* pick = nullptr;
    for (const auto& r : available_) {
      if (relUtf8(r.file, store_->dir()) == settings_.selectedRotation) pick = &r;
    }
    if (!pick && !available_.empty()) pick = &available_.front();
    if (pick) activate(*pick);
    else { engine_.reset(); activeFile_.clear(); }
  });
}

void App::pollIdentity(uint64_t now) {
  auto* id = static_cast<Mumble::Identity*>(api_->DataLink_Get(DL_MUMBLE_LINK_IDENTITY));
  auto spec = readSpec(id);
  bool changed = false;
  {
    std::lock_guard lock(m_);
    if (id && id->MapID != mapId_) {
      mapId_ = id->MapID;
      adapter_.reset();
      inCombat_ = false;
      if (engine_) engine_->onEvent(Event{EvKind::MapChange, now});
    }
    if (spec != spec_) {
      spec_ = spec;
      changed = true;
    }
  }
  if (changed) refreshRotations();
}

std::string App::slotLabel(uint32_t skill) const {
  std::string slot;
  if (engine_) {
    auto it = engine_->rotation().skills.find(skill);
    if (it != engine_->rotation().skills.end()) {
      if (!it->second.label.empty()) return it->second.label;
      slot = it->second.slot;
    }
  }
  if (slot.empty()) slot = skills_->slot(skill);
  auto it = settings_.slotLabels.find(slot);
  return it == settings_.slotLabels.end() ? std::string() : it->second;
}

void* App::icon(uint32_t skill) {
  const std::string url = skills_->iconUrl(skill);
  const std::string host = "https://render.guildwars2.com";
  if (url.rfind(host, 0) != 0) return nullptr;
  const std::string id = "RC_ICON_" + std::to_string(skill);
  Texture_t* t = api_->Textures_GetOrCreateFromURL(id.c_str(), host.c_str(), url.substr(host.size()).c_str());
  return t ? t->Resource : nullptr;
}

std::string App::clipboardText() const {
  std::string out;
  if (!OpenClipboard(nullptr)) return out;
  if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) {
    if (auto* w = static_cast<const wchar_t*>(GlobalLock(h))) {
      int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
      if (n > 1 && n < (1 << 20)) {
        out.resize(static_cast<size_t>(n - 1));
        WideCharToMultiByte(CP_UTF8, 0, w, -1, out.data(), n, nullptr, nullptr);
      }
      GlobalUnlock(h);
    }
  }
  CloseClipboard();
  return out;
}

}  // namespace rc::plugin
