#include <cstring>

#include "app.hpp"
#include "i18n.hpp"
#include "imgui.h"

namespace fs = std::filesystem;

namespace rc::plugin {

void App::renderOptions() {
  bool dirty = false;
  ImGui::TextWrapped("%s", tr("requiresArc"));
  ImGui::Separator();

  // --- Rotation ---
  ImGui::Text("%s", tr("rotation"));
  {
    std::lock_guard lock(m_);
    if (!spec_) {
      ImGui::TextDisabled("%s", tr("specUnknown"));
    } else if (available_.empty()) {
      ImGui::TextWrapped("%s", tr("noRotation"));
    } else {
      std::string current = "-";
      for (const auto& r : available_)
        if (r.file == activeFile_) current = r.rotation.name;
      if (ImGui::BeginCombo("##rotation", current.c_str())) {
        for (size_t i = 0; i < available_.size(); ++i) {
          bool selected = available_[i].file == activeFile_;
          std::string label = available_[i].rotation.name + "##" + std::to_string(i);
          if (ImGui::Selectable(label.c_str(), selected)) {
            activate(available_[i]);
            dirty = true;
          }
        }
        ImGui::EndCombo();
      }
      // Build template code of the active rotation, to paste in the game's build templates.
      if (engine_ && !engine_->rotation().buildCode.empty()) {
        const std::string& code = engine_->rotation().buildCode;
        ImGui::TextDisabled("%s:", tr("buildCode"));
        ImGui::SameLine();
        ImGui::TextUnformatted(code.size() > 48 ? (code.substr(0, 45) + "...").c_str() : code.c_str());
        ImGui::SameLine();
        if (ImGui::SmallButton(tr("copyBuildCode"))) {
          copyToClipboard(code);
          status_ = tr("copied");
        }
      }
    }
    if (busy_) ImGui::TextDisabled("%s", tr("updating"));
    if (!status_.empty()) {
      ImGui::PushTextWrapPos();
      ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.55f, 1.0f), "%s", status_.c_str());
      ImGui::PopTextWrapPos();
    }
  }

  if (ImGui::Button(tr("importClipboard"))) {
    std::string text = clipboardText();
    {
      std::lock_guard lock(m_);
      busy_ = true;
    }
    worker_.post([this, text] {
      auto r = store_->importCode(text);
      {
        std::lock_guard lock(m_);
        busy_ = false;
        if (auto* s = std::get_if<StoredRotation>(&r)) {
          status_ = tr("imported");
          selectedRotation_ = relUtf8(s->file, store_->dir());
        } else {
          status_ = std::get<std::string>(r);
        }
      }
      refreshRotations();
    });
  }
  ImGui::SameLine();
  if (ImGui::Button(tr("updateCommunity"))) {
    {
      std::lock_guard lock(m_);
      busy_ = true;
    }
    worker_.post([this] {
      auto rep = store_->updateFromIndex(kPublicBase);
      {
        std::lock_guard lock(m_);
        busy_ = false;
        if (!rep.error.empty()) {
          status_ = rep.error;
        } else {
          char buf[160];
          std::snprintf(buf, sizeof buf, tr("updateResult"), rep.added, rep.updated, rep.failed);
          status_ = buf;
        }
      }
      refreshRotations();
    });
  }
  if (auto errs = store_->lastErrors(); !errs.empty()) {
    ImGui::TextColored(ImVec4(1, 0.55f, 0.5f, 1), "%s", tr("invalidFiles"));
    for (const auto& e : errs) ImGui::BulletText("%s", e.c_str());
  }

  // --- Display ---
  ImGui::Separator();
  ImGui::Text("%s", tr("display"));
  ImGui::TextDisabled("%s", tr(queueStatus_));
  dirty |= ImGui::Checkbox(tr("showQueue"), &settings_.visible);
  ImGui::SliderFloat(tr("scale"), &settings_.scale, 0.5f, 3.0f, "%.2f");
  dirty |= ImGui::IsItemDeactivatedAfterEdit();
  ImGui::SliderFloat(tr("opacity"), &settings_.opacity, 0.1f, 1.0f, "%.2f");
  dirty |= ImGui::IsItemDeactivatedAfterEdit();
  dirty |= ImGui::Checkbox(tr("hideOutOfCombat"), &settings_.hideOutOfCombat);
  dirty |= ImGui::Checkbox(tr("locked"), &settings_.locked);
  dirty |= ImGui::Checkbox(tr("sound"), &settings_.soundOnDeviation);
  dirty |= ImGui::Checkbox(tr("reduceMotion"), &settings_.reduceMotion);

  // --- Key labels (also the key bindings used to detect skills that deal no damage) ---
  bool keysChanged = false;
  if (ImGui::CollapsingHeader(tr("keys"))) {
    ImGui::TextWrapped("%s", tr("keysHint"));
    if (!keysSource_.empty()) ImGui::TextDisabled("%s", keysSource_.c_str());
    if (ImGui::Button(tr("keysRead"))) {
      loadGameBinds();
      keysChanged = true;
      dirty = true;
    }
    ImGui::SameLine();
    dirty |= ImGui::Checkbox(tr("keysAuto"), &settings_.useGameBinds);
    for (auto& [slot, label] : settings_.slotLabels) {
      char buf[41];
      std::strncpy(buf, label.c_str(), sizeof buf - 1);
      buf[sizeof buf - 1] = 0;
      ImGui::SetNextItemWidth(160);
      if (ImGui::InputText(slot.c_str(), buf, sizeof buf)) {
        label = buf;
        dirty = true;
        keysChanged = true;
      }
    }
  }

  if (keysChanged) rebuildKeyMap();

  // --- Engine ---
  if (ImGui::CollapsingHeader(tr("engine"))) {
    auto& e = settings_.engine;
    int skip = static_cast<int>(e.openerSkipWindow), maxDev = static_cast<int>(e.maxDeviations);
    int preview = static_cast<int>(e.previewLength), flash = static_cast<int>(e.deviationFlashMs);
    float alac = static_cast<float>(e.alacrityRate);
    bool changed = false, released = false;
    changed |= ImGui::SliderInt(tr("skipWindow"), &skip, 0, 10);
    released |= ImGui::IsItemDeactivatedAfterEdit();
    changed |= ImGui::SliderInt(tr("maxDeviations"), &maxDev, 1, 20);
    released |= ImGui::IsItemDeactivatedAfterEdit();
    changed |= ImGui::SliderInt(tr("previewLength"), &preview, 1, 8);
    released |= ImGui::IsItemDeactivatedAfterEdit();
    changed |= ImGui::SliderInt(tr("flashMs"), &flash, 0, 3000);
    released |= ImGui::IsItemDeactivatedAfterEdit();
    changed |= ImGui::SliderFloat(tr("alacrityRate"), &alac, 0.0f, 1.0f, "%.2f");
    released |= ImGui::IsItemDeactivatedAfterEdit();
    if (changed) {
      e.openerSkipWindow = static_cast<uint32_t>(skip);
      e.maxDeviations = static_cast<uint32_t>(maxDev);
      e.previewLength = static_cast<uint32_t>(preview);
      e.deviationFlashMs = static_cast<uint32_t>(flash);
      e.alacrityRate = alac;
    }
    if (released) {  // rebuild the engine once, when the slider is let go
      {
        std::lock_guard lock(m_);
        engineCfg_ = e;
      }
      dirty = true;
      refreshRotations();
    }
  }

  // --- Language ---
  ImGui::Separator();
  int lang = settings_.language == "pt-BR" ? 1 : 0;
  const char* langs[] = {"English", "Português (BR)"};
  if (ImGui::Combo(tr("language"), &lang, langs, 2)) {
    settings_.language = lang == 1 ? "pt-BR" : "en";
    setLanguage(settings_.language);
    dirty = true;
  }

  // --- Debug ---
  if (ImGui::Checkbox(tr("debugEvents"), &settings_.debugEvents)) {
    debugEvents_ = settings_.debugEvents;
    dirty = true;
  }
  if (settings_.debugEvents) {
    std::lock_guard lock(m_);
    if (ImGui::Button(tr("copyDebug"))) {
      std::string all;
      for (auto it = debug_.rbegin(); it != debug_.rend(); ++it) all += *it + '\n';  // oldest first
      copyToClipboard(all);
    }
    ImGui::SameLine();
    if (ImGui::Button(tr("clearDebug"))) debug_.clear();
    ImGui::BeginChild("##rcdebug", ImVec2(0, 300), true);
    for (const auto& line : debug_) ImGui::TextUnformatted(line.c_str());
    ImGui::EndChild();
  }

  if (dirty) saveSettingsNow();
}

}  // namespace rc::plugin
