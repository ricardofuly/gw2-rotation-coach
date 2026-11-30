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

### How skills are detected

ArcDPS does not send skill casts to addons during a fight, so the addon combines two sources:

- **Damage** (ArcDPS chatbox channel, immediate): the first hit of a skill counts as using it; further hits within
  half its recharge are the same cast (wells, multi-hits).
- **Your keys** (read only, never blocked or sent): for skills that deal no damage — elixirs, entering/leaving
  shroud, weapon swap. Set **Keys** in the options to match your in-game bindings (Q, F1, Shift+2, M4…).
  Keys typed in chat are ignored.

Buffs (alacrity), combat state and weapon swaps come from the squad channel (~2 s delay).
Turn on **Show combat events (debug)** to see what the addon receives.

## Build

```powershell
cmake --preset x64-release
cmake --build --preset x64-release
./out/build/Release/rc_tests.exe
```

Requires Visual Studio 2026 (or the `ci` preset, which uses the newest installed Visual Studio) and CMake ≥ 3.25.

---

## PT-BR

Mostra as próximas skills da rotação em lutas reais e recalcula o caminho de volta quando você sai do roteiro.
**Só mostra informação — nunca aperta teclas.** Requer Nexus e ArcDPS. Coloque a DLL em `Guild Wars 2/addons/`,
ative no Nexus e, nas opções, use **Importar da área de transferência** (código `GW2RC1:` do editor web) ou
**Atualizar pela comunidade**.
