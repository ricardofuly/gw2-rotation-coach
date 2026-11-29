#include <windows.h>
#include "nexus/Nexus.h"
#include "imgui.h"

namespace {
AddonAPI_t* gApi = nullptr;
AddonDefinition_t gDef{};

void Render() {
  ImGui::Begin("Rotation Coach");
  ImGui::TextUnformatted("Rotation Coach loaded");
  ImGui::End();
}

void Load(AddonAPI_t* api) {
  gApi = api;
  ImGui::SetCurrentContext(static_cast<ImGuiContext*>(api->ImguiContext));
  ImGui::SetAllocatorFunctions(reinterpret_cast<void* (*)(size_t, void*)>(api->ImguiMalloc),
                               reinterpret_cast<void (*)(void*, void*)>(api->ImguiFree));
  api->GUI_Register(RT_Render, Render);
}

void Unload() {
  if (gApi) gApi->GUI_Deregister(Render);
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
