# GW2 Rotation Coach

A [Nexus](https://raidcore.gg/Nexus) addon for Guild Wars 2 that shows the next skills of a build's rotation in real
fights — raids, fractals, strikes — and recalculates the way back when you go off-script. It comes with a web editor
to build, import and share rotations, and a gallery of community rotations.

> The addon only **shows** information. It never presses keys, never automates input and never reads game memory.

**Web editor:** https://ricardofuly.github.io/gw2-rotation-coach/

## Features

- **Rotation queue in game**, styled like the skill bar: the next skill with a gold frame, the following ones, your
  keys inside each slot, recharge sweeps, a "Swap weapons" hint, and short animations for a correct cast, a mistake
  and a pause.
- **Built for real fights**: opener first, then a priority list; pauses when you stop dealing damage and restarts
  the opener when you come back; going off-script only flashes the queue, the next recommendation always starts
  from what you actually did.
- **Reads your keybinds** from the game's exported keybinds or Nexus, including secondary binds.
- **Web editor**: pick a specialization, drag skills into the opener, write priority rules with conditions (weapon set,
  buffs, attunement/shroud/kit, time since cast), preview the queue, import a dps.report / Elite Insights log as a
  draft, and export a `GW2RC1:` share code.
- **Community rotations**: drafts generated from public benchmark logs for every profession, refined by players via
  pull requests, with the build template code (`[&D...]`) when known.

## Install the addon

1. Install [Nexus](https://raidcore.gg/Nexus) and, through its addon library, **ArcDPS** (required: the addon reads your
   combat events from it).
2. Download `RotationCoach.dll` from the [latest release](https://github.com/ricardofuly/gw2-rotation-coach/releases)
   and put it in `Guild Wars 2/addons/`, then enable it in Nexus.
3. Open the Nexus options → **GW2 Rotation Coach**:
   - **Update from community** downloads the community rotations, or **Import from clipboard** takes a `GW2RC1:`
     code from the web editor.
   - **Keys → Read keys from the game** picks up your keybinds. Export them first in game:
     *Options (F11) → Control Options → save keybinds*. Keys you never changed use the game defaults.
4. The rotation for your current specialization is selected automatically. Hit a golem and play.

### How skills are detected

ArcDPS does not send skill casts to addons during a fight, so the addon combines:

- **damage** (ArcDPS chatbox channel, immediate): the first hit of a skill counts as using it;
- **your key presses** (read only) for skills that deal no damage — elixirs, entering/leaving shroud, weapon swap;
- **buffs, combat state and weapon swaps** from the squad channel (about 2 s late).

Turn on **Show combat events (debug)** in the options to see what the addon receives.

## Rotations and contributing

Rotations are JSON files in [`rotations/`](rotations/) following [`schema/rotation.schema.json`](schema/rotation.schema.json).
Most start as **benchmark drafts** generated from public golem benchmark logs: they have the opener and a priority
guess, but no conditions and no build code yet. Improving one in the web editor and opening a pull request is the most
useful contribution — see [`rotations/README.md`](rotations/README.md).

Bugs and ideas: [issues](https://github.com/ricardofuly/gw2-rotation-coach/issues).

## Development

```
addon/      Nexus addon (C++20, CMake, doctest)   core/ = pure logic, plugin/ = Nexus/ArcDPS/ImGui glue
web/        web editor (Vite, React, TypeScript, Vitest)
rotations/  community rotations, sources.json (benchmark logs) and the generated index.json
schema/     rotation format (JSON Schema) and a shared share-code test vector
docs/       design notes and implementation plans
```

**Web editor**

```powershell
npm --prefix web install
npm --prefix web run dev            # http://localhost:5173/gw2-rotation-coach/
npm --prefix web test -- --run
npm --prefix web run rotations:check
npm --prefix web run benchmarks     # generate drafts for new entries in rotations/sources.json
```

**Addon** (Visual Studio 2026, or the `ci` preset with any recent Visual Studio; CMake ≥ 3.25)

```powershell
cd addon
cmake --preset x64-release
cmake --build --preset x64-release
./out/build/Release/rc_tests.exe
```

GitHub Actions validate rotations on pull requests, publish the editor and rotations to GitHub Pages on every push to
`master`, and attach `RotationCoach.dll` to a release when a `v*` tag is pushed.

## Credits

- Benchmark logs: [Snow Crows](https://snowcrows.com/benchmarks) (linked in each draft's `meta.source`).
- [Nexus](https://raidcore.gg/Nexus) by Raidcore and [ArcDPS](https://www.deltaconnected.com/arcdps/) by deltaconnected.
- Skill data and icons: the official [Guild Wars 2 API](https://wiki.guildwars2.com/wiki/API:Main).
- Logs: [dps.report](https://dps.report) and Elite Insights.

Guild Wars 2 is a trademark of ArenaNet, LLC. This project is not affiliated with or endorsed by ArenaNet.

## License

[MIT](LICENSE)

---

## Português (BR)

Addon para o [Nexus](https://raidcore.gg/Nexus) do Guild Wars 2 que mostra as próximas skills da rotação em lutas reais
e recalcula o caminho de volta quando você sai do roteiro. **Só mostra informação: nunca aperta teclas.**

1. Instale o Nexus e o ArcDPS (pela biblioteca do Nexus).
2. Baixe `RotationCoach.dll` da [última versão](https://github.com/ricardofuly/gw2-rotation-coach/releases), coloque em
   `Guild Wars 2/addons/` e ative no Nexus.
3. Nas opções: **Atualizar pela comunidade** ou **Importar da área de transferência** (código `GW2RC1:` do
   [editor web](https://ricardofuly.github.io/gw2-rotation-coach/)), e **Teclas → Ler teclas do jogo** depois de
   exportar seus atalhos em *Opções (F11) → Controles → salvar*.

Rotações da comunidade ficam em [`rotations/`](rotations/); melhorias chegam por pull request.
