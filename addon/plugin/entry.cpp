#include <windows.h>

#include <memory>
#include "app.hpp"
#include "imgui.h"
#include "nexus/Nexus.h"

namespace {
AddonAPI_t* gApi = nullptr;
AddonDefinition_t gDef{};
std::unique_ptr<rc::plugin::App> gApp;
constexpr const char* kToggleBind = "KB_ROTATIONCOACH_TOGGLE";
constexpr const char* kCombatEvent = "EV_ARCDPS_COMBATEVENT_LOCAL_RAW";

void OnCombat(void* args) {
  if (gApp) gApp->onCombat(static_cast<const rc::plugin::EvCombatData*>(args));
}
void Render() {
  if (gApp) gApp->render();
}
void RenderOptions() {
  if (gApp) gApp->renderOptions();
}
void OnToggle(const char*, bool isRelease) {
  if (gApp && !isRelease) gApp->toggleVisible();
}

void Load(AddonAPI_t* api) {
  gApi = api;
  ImGui::SetCurrentContext(static_cast<ImGuiContext*>(api->ImguiContext));
  ImGui::SetAllocatorFunctions(reinterpret_cast<void* (*)(size_t, void*)>(api->ImguiMalloc),
                               reinterpret_cast<void (*)(void*, void*)>(api->ImguiFree));
  gApp = std::make_unique<rc::plugin::App>(api);
  api->Events_Subscribe(kCombatEvent, OnCombat);
  api->GUI_Register(RT_Render, Render);
  api->GUI_Register(RT_OptionsRender, RenderOptions);
  api->InputBinds_RegisterWithString(kToggleBind, OnToggle, "(null)");
}

void Unload() {
  if (gApi) {
    gApi->Events_Unsubscribe(kCombatEvent, OnCombat);
    gApi->GUI_Deregister(Render);
    gApi->GUI_Deregister(RenderOptions);
    gApi->InputBinds_Deregister(kToggleBind);
  }
  gApp.reset();  // joins the worker thread and saves settings
  gApi = nullptr;
}
}  // namespace

extern "C" __declspec(dllexport) AddonDefinition_t* GetAddonDef() {
  gDef.Signature = 0x52434F41;  // "RCOA" — unique addon id
  gDef.APIVersion = NEXUS_API_VERSION;
  gDef.Name = "GW2 Rotation Coach";
  gDef.Version = {RC_VERSION_MAJOR, RC_VERSION_MINOR, RC_VERSION_PATCH, 0};
  gDef.Author = "GW2 Rotation Coach contributors";
  gDef.Description = "Shows the next skills of a build rotation and how to get back on track. Requires ArcDPS.";
  gDef.Load = Load;
  gDef.Unload = Unload;
  gDef.Flags = AF_None;
  gDef.Provider = UP_GitHub;
  gDef.UpdateLink = "https://github.com/gw2-rotation-coach/gw2-rotation-coach";
  return &gDef;
}
