# GW2 Rotation Coach — Nexus addon

Shows the next skills of a build rotation in real fights, and recalculates the way back when you go off-script.
**It only shows information — it never presses keys or automates input.**

## Requirements

- [Nexus](https://raidcore.gg/Nexus) addon loader
- ArcDPS installed through Nexus (the addon reads your casts from ArcDPS combat events)

## Install

1. Download `RotationCoach.dll` from the latest GitHub release.
2. Put it in `Guild Wars 2/addons/` and enable it in the Nexus library.
3. Open Nexus options → GW2 Rotation Coach:
   - **Import from clipboard**: paste a `GW2RC1:` code exported from the web editor.
   - **Update from community**: downloads the community rotations.
4. The rotation for your current specialization is selected automatically.

## How it reads the fight

- Opener first: follow the sequence; skipping up to two steps is fine.
- Then priority: the first rule whose conditions are met and whose skill is ready.
- No damage for a few seconds → the queue fades (paused). Coming back restarts the opener if the rotation asks for it.
- Going off-script only flashes the queue briefly; the next recommendation always starts from what you actually did.

Known limitation: ArcDPS may not report some non-damaging skills. Turn on **Show combat events (debug)** in the
options to see what the addon receives.

## Build

```powershell
cmake --preset x64-release
cmake --build --preset x64-release
./out/build/Release/rc_tests.exe
```

Requires Visual Studio 2026 (or use the `ci` preset with Visual Studio 2022) and CMake ≥ 3.25.

---

## PT-BR

Mostra as próximas skills da rotação em lutas reais e recalcula o caminho de volta quando você sai do roteiro.
**Só mostra informação — nunca aperta teclas.** Requer Nexus e ArcDPS. Coloque a DLL em `Guild Wars 2/addons/`,
ative no Nexus e, nas opções, use **Importar da área de transferência** (código `GW2RC1:` do editor web) ou
**Atualizar pela comunidade**.
