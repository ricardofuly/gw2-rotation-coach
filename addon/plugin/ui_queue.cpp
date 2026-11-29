#include <windows.h>
#include <mmsystem.h>

#include "app.hpp"
#include "i18n.hpp"
#include "imgui.h"

namespace rc::plugin {

void App::render() {
  const uint64_t now = timeGetTime();  // same clock as ArcDPS event times
  pollIdentity(now);
  if (toggleRequested_.exchange(false)) {
    settings_.visible = !settings_.visible;
    saveSettingsNow();
  }
  if (!settings_.visible) return;

  struct Item { uint32_t skill; void* tex; std::string name, key; };
  std::vector<Item> items;
  Recommendation rec;
  bool hasEngine = false;
  bool combat = false;
  {
    std::lock_guard lock(m_);
    combat = inCombat_;
    if (engine_) {
      hasEngine = true;
      engine_->tick(now);
      rec = engine_->current(now);
      for (uint32_t s : rec.queue) items.push_back({s, nullptr, skills_->shortName(s), slotLabel(s)});
    }
    if (rec.recentDeviation && !lastFlash_ && settings_.soundOnDeviation)
      PlaySoundW(L"SystemExclamation", nullptr, SND_ALIAS | SND_ASYNC | SND_NODEFAULT);
    lastFlash_ = rec.recentDeviation;
  }
  if (!hasEngine || items.empty()) return;
  if (settings_.hideOutOfCombat && !combat) return;
  for (auto& it : items) it.tex = icon(it.skill);

  ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar |
                           ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize |
                           ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoFocusOnAppearing |
                           ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings;
  if (settings_.locked) flags |= ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoInputs;

  ImGui::SetNextWindowPos(ImVec2(settings_.posX, settings_.posY), ImGuiCond_FirstUseEver);
  if (ImGui::Begin("##RotationCoachQueue", nullptr, flags)) {
    const float alpha = settings_.opacity * (rec.paused ? 0.4f : 1.0f);
    const ImVec4 gold(0.85f, 0.71f, 0.35f, alpha);
    const ImVec4 red(1.0f, 0.35f, 0.3f, alpha);
    for (size_t i = 0; i < items.size(); ++i) {
      const float size = (i == 0 ? 64.0f : 44.0f) * settings_.scale;
      if (i > 0) ImGui::SameLine(0, 6.0f * settings_.scale);
      ImGui::BeginGroup();
      if (i > 0) ImGui::Dummy(ImVec2(0, 64.0f * settings_.scale - size));  // align small icons to the bottom
      const ImVec4 border = i == 0 ? (rec.recentDeviation ? red : gold) : ImVec4(0, 0, 0, 0);
      if (items[i].tex) {
        ImGui::Image(items[i].tex, ImVec2(size, size), ImVec2(0, 0), ImVec2(1, 1), ImVec4(1, 1, 1, alpha), border);
      } else {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.15f, 0.18f, 0.25f, alpha));
        ImGui::Button(items[i].name.c_str(), ImVec2(size, size));
        ImGui::PopStyleColor();
      }
      if (!items[i].key.empty()) {
        const float w = ImGui::CalcTextSize(items[i].key.c_str()).x;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (size - w) * 0.5f);
        ImGui::TextColored(ImVec4(1, 1, 1, alpha), "%s", items[i].key.c_str());
      }
      ImGui::EndGroup();
      if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", items[i].name.c_str());
    }
    if (rec.paused) ImGui::TextColored(ImVec4(1, 1, 1, 0.6f * settings_.opacity), "%s", tr("paused"));
    const ImVec2 pos = ImGui::GetWindowPos();
    if (pos.x != settings_.posX || pos.y != settings_.posY) {
      settings_.posX = pos.x;
      settings_.posY = pos.y;
    }
  }
  ImGui::End();
}

}  // namespace rc::plugin
