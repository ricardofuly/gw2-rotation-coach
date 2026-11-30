#include "app.hpp"

#include <windows.h>
#include <mmsystem.h>

#include <shlobj.h>

#include <cstdio>
#include <fstream>
#include <sstream>
#include "core/rotation.hpp"
#include "i18n.hpp"
#include "mumble/Mumble.h"

namespace fs = std::filesystem;

namespace rc::plugin {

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
    case EvKind::SkillHit: return "SkillHit";
    case EvKind::MapChange: return "MapChange";
  }
  return "?";
}
}  // namespace

App::App(AddonAPI_t* api)
    : api_(api), worker_([this](const std::string& err) {
        std::lock_guard lock(m_);
        busy_ = false;
        status_ = err;
      }) {
  const char* d = api->Paths_GetAddonDirectory("RotationCoach");
  dir_ = fs::path(reinterpret_cast<const char8_t*>(d ? d : "RotationCoach"));
  std::error_code ec;
  fs::create_directories(dir_, ec);
  settingsFile_ = dir_ / "settings.json";
  settings_ = loadSettings(settingsFile_);
  setLanguage(settings_.language);
  debugEvents_ = settings_.debugEvents;
  selectedRotation_ = settings_.selectedRotation;
  engineCfg_ = settings_.engine;
  if (settings_.useGameBinds) loadGameBinds();
  keyMap_ = buildKeyMap(settings_.slotLabels);
  skills_ = std::make_unique<SkillDb>(dir_ / "cache", winHttpGet);
  store_ = std::make_unique<RotationStore>(dir_ / "rotations", winHttpGet);
}

App::~App() {
  worker_.stop();  // no job may touch members while we save and tear down
  saveSettingsNow();
}

void App::saveSettingsNow() {
  Settings copy = settings_;
  {
    std::lock_guard lock(m_);
    copy.selectedRotation = selectedRotation_;
  }
  settings_.selectedRotation = copy.selectedRotation;
  saveSettings(copy, settingsFile_);
}

void App::toggleVisible() { toggleRequested_ = true; }

void App::loadGameBinds() {
  fs::path documents;
  PWSTR docs = nullptr;
  if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, nullptr, &docs))) documents = docs;
  CoTaskMemFree(docs);
  const char* nexusDir = api_->Paths_GetAddonDirectory("Nexus");
  auto file = findGameBindsFile(fs::path(reinterpret_cast<const char8_t*>(nexusDir ? nexusDir : "")), documents);
  if (!file) {
    keysSource_ = tr("keysNoFile");
    return;
  }
  std::ifstream in(*file, std::ios::binary);
  std::stringstream ss;
  ss << in.rdbuf();
  // The game only lists changed actions: anything not in the file is at its default key.
  const auto defaults = Settings::defaultSlotLabels();
  const auto binds = parseGameBinds(ss.str(), defaults);
  for (auto& [slot, key] : settings_.slotLabels) {
    auto it = binds.find(slot);
    key = it != binds.end() ? it->second : defaults.at(slot);
  }
  const auto name = file->filename().u8string();
  char buf[256];
  std::snprintf(buf, sizeof buf, tr("keysFromFile"), std::string(name.begin(), name.end()).c_str(),
                static_cast<int>(binds.size()), static_cast<int>(settings_.slotLabels.size() - binds.size()));
  keysSource_ = buf;
}

void App::rebuildKeyMap() {
  KeyMap m = buildKeyMap(settings_.slotLabels);
  std::lock_guard lock(m_);
  keyMap_ = std::move(m);
}

void App::onWndProc(unsigned msg, uint64_t wParam, int64_t lParam) {
  auto chord = chordFromMessage(msg, wParam, lParam, GetKeyState(VK_SHIFT) < 0, GetKeyState(VK_CONTROL) < 0,
                                GetKeyState(VK_MENU) < 0);
  if (!chord) return;
  if (auto* link = static_cast<const Mumble::Data*>(api_->DataLink_Get(DL_MUMBLE_LINK)))
    if (link->Context.IsTextboxFocused) return;  // typing in chat
  const uint64_t now = timeGetTime();
  std::lock_guard lock(m_);
  const std::string slot = keyMap_.match(*chord);
  if (slot.empty() || !engine_) return;
  auto skill = engine_->onSlotPress(slot, now);
  if (debugEvents_) {
    char line[160];
    std::snprintf(line, sizeof line, "KEY %llu %s -> %s", static_cast<unsigned long long>(now), slot.c_str(),
                  skill ? (std::to_string(*skill) + " (" + skills_->shortName(*skill) + ")").c_str() : "-");
    debug_.push_front(line);
    if (debug_.size() > 200) debug_.pop_back();
  }
}

void App::onCombat(const EvCombatData* data, bool squad) {
  if (!data || !data->ev) return;  // ev == nullptr → agent update
  std::lock_guard lock(m_);
  const auto& ev = *data->ev;
  const bool srcSelf = data->src && data->src->IsSelf;
  const bool dstSelf = data->dst && data->dst->IsSelf;
  // Raw lines for diagnosis; skip boon spam (buff statechanges, stack updates) except alacrity.
  const bool boonNoise = (ev.IsStatechange >= 69 && ev.IsStatechange <= 72) || ev.IsStatechange == 27 ||
                         ev.IsStatechange == 28;
  const bool squadDamage = squad && ev.IsStatechange == 0 && ev.IsActivation == 0 && ev.IsBuffRemove == 0;
  if (debugEvents_ && (srcSelf || dstSelf) && !squadDamage && (!boonNoise || ev.SkillID == kAlacrity)) {
    char line[256];
    std::snprintf(line, sizeof line, "%s %llu act=%u sc=%u buff=%u rem=%u skill=%u (%s) val=%d bdmg=%d iff=%u %s>%s",
                  squad ? "SQ" : "LO", static_cast<unsigned long long>(ev.Time), ev.IsActivation, ev.IsStatechange,
                  ev.Buff, ev.IsBuffRemove, ev.SkillID, data->skillname ? data->skillname : "-", ev.Value,
                  ev.BuffDamage, ev.IFF, srcSelf ? "me" : "x", dstSelf ? "me" : "x");
    debug_.push_front(line);
    if (debug_.size() > 200) debug_.pop_back();
  }
  const uint64_t arrival = timeGetTime();
  const uint64_t when = clock_.toAddonTime(ev.Time, arrival, !squad);
  for (Event e : adapter_.translate(ev, data->src, data->dst, squad ? Channel::Squad : Channel::Local)) {
    e.timeMs = when;  // one clock for events, keys and rendering
    // Dealing damage means we are fighting, even if the enter-combat event was missed.
    if (e.kind == EvKind::CombatEnter || e.kind == EvKind::SkillHit || e.kind == EvKind::DamageToTarget) inCombat_ = true;
    if (e.kind == EvKind::CombatExit) inCombat_ = false;
    if (engine_) engine_->onEvent(e);
    const bool boonEvent = (e.kind == EvKind::BuffApply || e.kind == EvKind::BuffRemove) && e.skillId != kAlacrity;
    if (debugEvents_ && e.kind != EvKind::DamageToTarget && !boonEvent) {
      char line[160];
      std::snprintf(line, sizeof line, "  -> %llu %s skill=%u value=%d", static_cast<unsigned long long>(e.timeMs),
                    kindName(e.kind), e.skillId, e.value);
      debug_.push_front(line);
      if (debug_.size() > 200) debug_.pop_back();
    }
  }
}

void App::activate(const StoredRotation& r) {
  engine_ = std::make_unique<RotationEngine>(r.rotation, *skills_, engineCfg_);
  activeFile_ = r.file;
  selectedRotation_ = relUtf8(r.file, store_->dir());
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
      if (relUtf8(r.file, store_->dir()) == selectedRotation_) pick = &r;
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
  return it == settings_.slotLabels.end() ? std::string() : primaryKey(it->second);
}

void* App::icon(uint32_t skill) {
  const std::string url = skills_->iconUrl(skill);
  const std::string host = "https://render.guildwars2.com";
  if (url.rfind(host, 0) != 0) return nullptr;
  const std::string id = "RC_ICON_" + std::to_string(skill);
  Texture_t* t = api_->Textures_GetOrCreateFromURL(id.c_str(), host.c_str(), url.substr(host.size()).c_str());
  return t ? t->Resource : nullptr;
}

void App::copyToClipboard(const std::string& text) const {
  int n = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
  if (n <= 0 || !OpenClipboard(nullptr)) return;
  EmptyClipboard();
  if (HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, static_cast<size_t>(n) * sizeof(wchar_t))) {
    if (auto* w = static_cast<wchar_t*>(GlobalLock(mem))) {
      MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, w, n);
      GlobalUnlock(mem);
      if (!SetClipboardData(CF_UNICODETEXT, mem)) GlobalFree(mem);
    } else {
      GlobalFree(mem);
    }
  }
  CloseClipboard();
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
