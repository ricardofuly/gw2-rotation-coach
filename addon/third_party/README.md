# Third-party headers

Vendored verbatim (MIT licensed; licenses alongside):

| Folder | Source | Commit |
|---|---|---|
| `nexus/Nexus.h` | https://github.com/RaidcoreGG/RCGG-lib-nexus-api | 9b2c53df86c00db6495642bfcff2d0611bd957ef |
| `arcdps/ArcDPS.h` | https://github.com/RaidcoreGG/RCGG-lib-arcdps-api | e58d6a87b77d831b60c00057fd3b338591c92043 |
| `mumble/Mumble.h` | https://github.com/RaidcoreGG/RCGG-lib-mumble-api | 8c93788c3042dd6b401c0a93d17e34e1d4414e9a |

Fetched by CMake (FetchContent): nlohmann/json, miniz, doctest, and Dear ImGui **1.80** from
https://github.com/RaidcoreGG/imgui18000 @ 58075c4414b985b352d10718b02a8c43f25efd7c (the version Nexus embeds;
the ImGui context is shared with Nexus, so versions must match).

## Verified API facts (2026-11-29)

- `NEXUS_API_VERSION` = 6. Export `AddonDefinition_t* GetAddonDef()`; `Load(AddonAPI_t*)`, `Unload()`.
- ImGui: `ImGui::SetCurrentContext((ImGuiContext*)api->ImguiContext)` and
  `ImGui::SetAllocatorFunctions((void*(*)(size_t, void*))api->ImguiMalloc, (void(*)(void*, void*))api->ImguiFree)`.
- Render: `api->GUI_Register(RT_Render | RT_OptionsRender, cb)`, `api->GUI_Deregister(cb)`.
- Events: `api->Events_Subscribe(id, cb)` / `Events_Unsubscribe`.
- ArcDPS combat via the Nexus ArcDPS integration: event `EV_ARCDPS_COMBATEVENT_LOCAL_RAW`, payload
  `struct EvCombatData { ArcDPS::CombatEvent* ev; ArcDPS::AgentShort* src; ArcDPS::AgentShort* dst; char* skillname; uint64_t id; uint64_t revision; }`
  (from RaidcoreGG/GW2-Arcdps-Integration `src/Globals.h`). `ev == nullptr` means an agent update.
- Activation values: `ACTV_START`, `ACTV_CANCEL_FIRE`, `ACTV_CANCEL_CANCEL`, `ACTV_RESET`. Weapon swap:
  `CBTS_WEAPSWAP` with `DestinationAgent` = new set id (land 4/5, water 0/1).
- MumbleLink: `api->DataLink_Get(DL_MUMBLE_LINK_IDENTITY)` → `Mumble::Identity*` (`Profession`, `Specialization`).
- Paths: `api->Paths_GetAddonDirectory("RotationCoach")`. Textures: `api->Textures_GetOrCreateFromURL(id, remote, endpoint)`.
- Confirmed in game (2026-11-29): no skill activations arrive in realtime on either channel (evtc README:
  animation events are "realtime: no"). LOCAL (chatbox) has damage immediately, with negative Value. SQUAD has
  damage ~2 s late plus buffs as statechanges 69 BUFFAPPLY / 71 BUFFREMOVE_SINGLE / 72 BUFFREMOVE_ALL (newer than
  this ArcDPS.h). Casts are therefore inferred from first hits + key presses (Nexus WndProc_Register).
