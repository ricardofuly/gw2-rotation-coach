#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "app.hpp"
#include "i18n.hpp"
#include "imgui.h"

namespace rc::plugin {
namespace {

constexpr float kPi = 3.14159265f;
constexpr uint64_t kAdvanceMs = 220, kShakeMs = 260;

ImU32 rgba(int r, int g, int b, float a) { return IM_COL32(r, g, b, static_cast<int>(std::clamp(a, 0.0f, 1.0f) * 255)); }
float easeOut(float t) { return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t); }
float progress(uint64_t now, uint64_t start, uint64_t dur) {
  if (start == 0 || now < start) return 1.0f;
  return std::min(1.0f, static_cast<float>(now - start) / static_cast<float>(dur));
}

/// White text with a black outline, like the game's skill bar labels.
void outlined(ImDrawList* dl, ImFont* font, float size, ImVec2 pos, const char* text, float alpha,
              ImU32 fill = 0) {
  const ImU32 black = rgba(0, 0, 0, alpha * 0.9f);
  const float o = std::max(1.0f, size / 14.0f);
  for (int dx = -1; dx <= 1; ++dx)
    for (int dy = -1; dy <= 1; ++dy)
      if (dx || dy) dl->AddText(font, size, ImVec2(pos.x + dx * o, pos.y + dy * o), black, text);
  dl->AddText(font, size, pos, fill ? fill : rgba(255, 255, 255, alpha), text);
}

ImVec2 textSize(ImFont* font, float size, const char* text) { return font->CalcTextSizeA(size, FLT_MAX, 0, text); }

void outlinedCentered(ImDrawList* dl, ImFont* font, float size, ImVec2 center, const char* text, float alpha,
                      ImU32 fill = 0) {
  const ImVec2 ts = textSize(font, size, text);
  outlined(dl, font, size, ImVec2(center.x - ts.x / 2, center.y - ts.y / 2), text, alpha, fill);
}

/// Dark clock-wipe for the part of the recharge still left (frac 0..1, from 12 o'clock), as on the game bar.
void drawSweep(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float frac, float alpha) {
  if (frac <= 0) return;
  const ImVec2 c((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f);
  const float r = (p1.x - p0.x) * 0.75f;
  dl->PushClipRect(p0, p1, true);
  const float start = -kPi / 2, end = start + 2 * kPi * std::min(frac, 1.0f);
  for (float a0 = start; a0 < end; a0 += kPi / 2) {
    const float a1 = std::min(a0 + kPi / 2, end);
    dl->PathLineTo(c);
    dl->PathArcTo(c, r, a0, a1, 12);
    dl->PathFillConvex(rgba(0, 0, 0, 0.6f * alpha));
  }
  dl->PopClipRect();
}

/// Square skill slot with the game's dark frame.
void drawSlot(ImDrawList* dl, ImFont* font, void* tex, const std::string& name, ImVec2 p0, ImVec2 p1, float s,
              float alpha, bool grey) {
  const int t = grey ? 120 : 255;
  dl->AddRectFilled(ImVec2(p0.x - 2 * s, p0.y - 2 * s), ImVec2(p1.x + 2 * s, p1.y + 2 * s), rgba(5, 5, 5, alpha));
  if (tex) {
    dl->AddImage(tex, p0, p1, ImVec2(0, 0), ImVec2(1, 1), rgba(t, t, t, alpha));
  } else {
    dl->AddRectFilled(p0, p1, rgba(40, 40, 44, alpha));
    const std::string shortName = name.substr(0, 4);
    outlined(dl, font, 12 * s, ImVec2(p0.x + 3 * s, p0.y + 3 * s), shortName.c_str(), alpha);
  }
  dl->AddRect(p0, p1, rgba(255, 255, 255, 0.14f * alpha));  // faint bevel
}

/// Two arrows (⇄) for the weapon swap tile.
void drawSwapGlyph(ImDrawList* dl, ImVec2 p0, ImVec2 p1, float s, float alpha) {
  const float w = p1.x - p0.x, h = p1.y - p0.y;
  const ImU32 col = rgba(240, 214, 140, alpha);
  const float th = 3 * s, l = p0.x + w * 0.22f, r = p1.x - w * 0.22f, y1 = p0.y + h * 0.36f, y2 = p0.y + h * 0.64f, hd = w * 0.13f;
  dl->AddLine(ImVec2(l, y1), ImVec2(r, y1), col, th);
  dl->AddTriangleFilled(ImVec2(r + hd * 0.6f, y1), ImVec2(r - hd, y1 - hd), ImVec2(r - hd, y1 + hd), col);
  dl->AddLine(ImVec2(r, y2), ImVec2(l, y2), col, th);
  dl->AddTriangleFilled(ImVec2(l - hd * 0.6f, y2), ImVec2(l + hd, y2 - hd), ImVec2(l + hd, y2 + hd), col);
}

}  // namespace

void App::render() {
  const uint64_t now = timeGetTime();  // same clock as the (synced) ArcDPS event times
  pollIdentity(now);
  if (toggleRequested_.exchange(false)) {
    settings_.visible = !settings_.visible;
    saveSettingsNow();
  }
  if (!settings_.visible) { queueStatus_ = "statusOff"; return; }

  struct Item { uint32_t skill; void* tex; std::string name, key; float frac; uint32_t readyIn; };
  std::vector<Item> items;
  Recommendation rec;
  bool hasEngine = false, combat = false, hasSpec = false;
  {
    std::lock_guard lock(m_);
    combat = inCombat_;
    hasSpec = spec_.has_value();
    if (engine_) {
      hasEngine = true;
      engine_->tick(now);
      rec = engine_->current(now);
      for (size_t i = 0; i < rec.queue.size(); ++i) {
        const uint32_t s = rec.queue[i];
        const uint32_t left = i < rec.readyInMs.size() ? rec.readyInMs[i] : 0;
        std::optional<uint32_t> total;
        auto ov = engine_->rotation().skills.find(s);
        if (ov != engine_->rotation().skills.end() && ov->second.rechargeMs) total = ov->second.rechargeMs;
        else total = skills_->baseRechargeMs(s);
        const float frac = (left > 0 && total && *total > 0) ? std::min(1.0f, left / static_cast<float>(*total)) : 0.0f;
        items.push_back({s, nullptr, skills_->shortName(s), slotLabel(s), frac, left});
      }
    }
    if (rec.recentDeviation && !lastFlash_ && settings_.soundOnDeviation)
      PlaySoundW(L"SystemExclamation", nullptr, SND_ALIAS | SND_ASYNC | SND_NODEFAULT);
    lastFlash_ = rec.recentDeviation;
  }
  if (!hasEngine || items.empty()) { queueStatus_ = hasSpec ? "statusNoRotation" : "statusNoSpec"; return; }
  if (settings_.hideOutOfCombat && !combat) { queueStatus_ = "statusHiddenCombat"; return; }
  queueStatus_ = "statusVisible";
  for (auto& it : items) it.tex = icon(it.skill);

  // Animation triggers.
  const bool motion = !settings_.reduceMotion;
  if (rec.recentDeviation && !anim_.deviation) anim_.shakeAt = now;
  anim_.deviation = rec.recentDeviation;
  if (anim_.first != 0 && items[0].skill != anim_.first && !rec.recentDeviation) {
    anim_.advanceAt = now;
    anim_.popped = anim_.first;
    anim_.poppedTex = anim_.firstTex;
  }
  anim_.first = items[0].skill;
  anim_.firstTex = items[0].tex;

  ImGuiWindowFlags flags =ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar |
                           ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize |
                           ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoFocusOnAppearing |
                           ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoSavedSettings;
  if (settings_.locked) flags |= ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoInputs;

  // Nexus's UI font matches the game better than ImGui's default.
  ImFont* font = ImGui::GetFont();
  if (auto* link = static_cast<NexusLinkData_t*>(api_->DataLink_Get(DL_NEXUS_LINK)); link && link->Font)
    font = static_cast<ImFont*>(link->Font);
  const std::string swapKey = primaryKey(settings_.slotLabels["swap"]);

  ImGui::SetNextWindowPos(ImVec2(settings_.posX, settings_.posY), ImGuiCond_FirstUseEver);
  if (ImGui::Begin("##RotationCoachQueue", nullptr, flags)) {
    // Design A ("Game bar"): game-style slots, key inside each slot, tight square shade behind the title and
    // the bottom half of the slots. When a swap is needed, the swap tile takes the next skill's place.
    const float s = settings_.scale;
    const float big = 64 * s, small = 48 * s, gap = 10 * s, labelH = 22 * s, padX = 6 * s, padTop = 3 * s, padBottom = 4 * s;
    const bool swapTile = rec.needSwap;
    const float alpha = settings_.opacity;
    const size_t smallCount = swapTile ? items.size() : items.size() - 1;
    const float width = padX * 2 + big + smallCount * (gap + small);
    const float rowTop = labelH + padTop + 10 * s;
    const float height = rowTop + big + padBottom;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 o = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(width, height));
    const float baseY = o.y + rowTop + big;  // bottom edge of every slot

    // Shade: a band behind the title and the bottom half of the slots, square, fading out toward the middle.
    const ImU32 shade = rgba(0, 0, 0, 0.5f * alpha), clear = rgba(0, 0, 0, 0);
    const float x0 = o.x, x1 = o.x + width;
    dl->AddRectFilled(ImVec2(x0, o.y), ImVec2(x1, o.y + padTop + labelH), shade);
    dl->AddRectFilledMultiColor(ImVec2(x0, o.y + padTop + labelH), ImVec2(x1, o.y + padTop + labelH + 8 * s), shade, shade, clear, clear);
    const float fadeTop = baseY - big * 0.48f, fadeEnd = baseY - big * 0.32f;
    dl->AddRectFilledMultiColor(ImVec2(x0, fadeTop), ImVec2(x1, fadeEnd), clear, clear, shade, shade);
    dl->AddRectFilled(ImVec2(x0, fadeEnd), ImVec2(x1, baseY + padBottom), rgba(0, 0, 0, 0.55f * alpha));

    // Title: swap hint, or opener progress / priority, in gold.
    char label[64];
    ImU32 labelCol = rgba(240, 214, 140, alpha);
    if (rec.paused) std::snprintf(label, sizeof label, "%s", tr("paused"));
    else if (swapTile) std::snprintf(label, sizeof label, "%s", tr("swapHint"));
    else if (rec.mode == Mode::Opener && rec.openerTotal > 0)
      std::snprintf(label, sizeof label, "%s %zu / %zu", tr("opener"), rec.openerDone + 1, rec.openerTotal);
    else {
      std::snprintf(label, sizeof label, "%s", tr("priority"));
      labelCol = rgba(255, 255, 255, alpha);
    }
    outlined(dl, font, 16 * s, ImVec2(o.x + padX, o.y + padTop), label, alpha, labelCol);

    const float tAdv = motion ? easeOut(progress(now, anim_.advanceAt, kAdvanceMs)) : 1.0f;
    const float slide = (1.0f - tAdv) * (gap + small);
    float shake = 0;
    if (motion && anim_.shakeAt && now - anim_.shakeAt < kShakeMs) {
      const float t = (now - anim_.shakeAt) / static_cast<float>(kShakeMs);
      shake = std::sin(t * 2 * kPi * 3) * 6 * s * (1 - t);
    }
    const float pulse = motion && !rec.paused ? 0.5f + 0.5f * std::sin(now / 1000.0f * 2 * kPi / 1.4f) : 0.0f;
    float x = o.x + padX + shake;

    // Key inside the slot, bottom-right, white with a black outline (as on the game bar).
    auto keyInside = [&](ImVec2 p1, const std::string& key, float size, float a) {
      if (key.empty()) return;
      const ImVec2 ts = textSize(font, size, key.c_str());
      outlined(dl, font, size, ImVec2(p1.x - ts.x - 3 * s, p1.y - ts.y - 1 * s), key.c_str(), a);
    };
    auto goldFrame = [&](ImVec2 p0, ImVec2 p1, ImU32 col) {
      const float off = (2 + 2 * pulse) * s;
      dl->AddRect(ImVec2(p0.x - off, p0.y - off), ImVec2(p1.x + off, p1.y + off), col, 0, 0, 2.5f * s);
    };

    if (swapTile) {
      const ImVec2 p0(x, baseY - big), p1(x + big, baseY);
      dl->AddRectFilled(ImVec2(p0.x - 2 * s, p0.y - 2 * s), ImVec2(p1.x + 2 * s, p1.y + 2 * s), rgba(5, 5, 5, alpha));
      dl->AddRectFilled(p0, p1, rgba(43, 37, 24, alpha));
      dl->AddRect(p0, p1, rgba(255, 255, 255, 0.14f * alpha));
      drawSwapGlyph(dl, p0, p1, s, alpha);
      goldFrame(p0, p1, rgba(222 + int(25 * pulse), 178 + int(40 * pulse), 82 + int(50 * pulse), alpha));
      keyInside(p1, swapKey, 18 * s, alpha);
      x += big + gap;
    }

    for (size_t i = 0; i < items.size(); ++i) {
      const bool hero = i == 0 && !swapTile;  // the big "use now" slot
      const float sz = hero ? big : small;
      float a = alpha;
      if (swapTile) a *= 0.55f;  // waiting for the swap
      const float ix = x + (hero ? 0 : slide);
      const ImVec2 p0(ix, baseY - sz), p1(ix + sz, baseY);

      drawSlot(dl, font, items[i].tex, items[i].name, p0, p1, s, a, rec.paused);
      drawSweep(dl, p0, p1, items[i].frac, a);
      if (items[i].readyIn > 0) {
        char secs[8];
        std::snprintf(secs, sizeof secs, "%u", (items[i].readyIn + 999) / 1000);
        outlinedCentered(dl, font, (hero ? 24 : 20) * s, ImVec2((p0.x + p1.x) / 2, (p0.y + p1.y) / 2), secs, a);
      }
      if (hero)
        goldFrame(p0, p1, rec.recentDeviation ? rgba(255, 110, 90, a)
                                              : rgba(222 + int(25 * pulse), 178 + int(40 * pulse), 82 + int(50 * pulse), a));
      keyInside(p1, items[i].key, (hero ? 18 : 14) * s, a);
      if (ImGui::IsMouseHoveringRect(p0, p1)) ImGui::SetTooltip("%s", items[i].name.c_str());
      x += sz + gap;
    }

    // Pop: the skill just used grows, gets a green frame and fades where the next one now sits.
    if (motion && anim_.popped && tAdv < 1.0f && !swapTile) {
      const float t = progress(now, anim_.advanceAt, kAdvanceMs);
      const float grow = 1.0f + 0.15f * std::sin(t * kPi);
      const float cx = o.x + padX + big / 2, cy = baseY - big / 2, half = big / 2 * grow;
      const ImVec2 p0(cx - half, cy - half), p1(cx + half, cy + half);
      drawSlot(dl, font, anim_.poppedTex, "", p0, p1, s, alpha * (1 - t), false);
      dl->AddRect(ImVec2(p0.x - 3 * s, p0.y - 3 * s), ImVec2(p1.x + 3 * s, p1.y + 3 * s), rgba(120, 220, 140, alpha * (1 - t)), 0,
                  0, 2.5f * s);
    }

    const ImVec2 pos = ImGui::GetWindowPos();
    if (pos.x != settings_.posX || pos.y != settings_.posY) {
      settings_.posX = pos.x;
      settings_.posY = pos.y;
    }
  }
  ImGui::End();
}

}  // namespace rc::plugin
