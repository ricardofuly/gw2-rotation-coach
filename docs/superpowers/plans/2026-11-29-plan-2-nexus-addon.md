# Plano 2 — Addon Nexus (GW2 Rotation Coach)

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** DLL para o Nexus que lê os eventos de combate do ArcDPS, acompanha cooldowns e estado do player e mostra a fila de skills recomendada, com abertura, prioridade, pausa no downtime e recuperação após desvios.

**Architecture:** Duas camadas. `addon/core/` é C++ puro, sem Windows, Nexus ou ArcDPS: modelo da rotação, decodificação do código, cooldowns, estado e motor. É coberto por testes doctest que rodam fora do jogo. `addon/plugin/` é a casca fina do Nexus: traduz eventos do ArcDPS para eventos neutros do core, desenha com ImGui, carrega e baixa rotações e lê a spec pelo MumbleLink.

**Tech Stack:** C++20, MSVC x64 (Visual Studio 18 instalado), CMake ≥ 3.25, FetchContent (nlohmann_json, miniz, doctest), ImGui na mesma versão usada pelo Nexus, cabeçalho da API do Nexus, cabeçalho do combat API do ArcDPS, WinHTTP.

**Spec:** `docs/superpowers/specs/2026-11-29-gw2-rotation-coach-design.md`

**Depende do Plano 1:** formato `Rotation` (Plano 1, Task 1), código `GW2RC1:` e o vetor de teste em `schema/testdata/` (Plano 1, Task 2), e `rotations/index.json` publicado em `PUBLIC_BASE/rotations/` (Plano 1, Tasks 3 e 8).

## Global Constraints

- O addon **nunca** envia input ao jogo. Ele só lê eventos e desenha.
- Skills e buffs sempre por ID da API do GW2. Alacrity = buff `30328`, Quickness = buff `1187`.
- Código de compartilhamento: `GW2RC1:` + base64url sem padding + deflate raw. Espaços e quebras de linha são ignorados.
- `formatVersion` > 1 → recusar com "Rotation was made with a newer version".
- Interface em inglês com tradução PT-BR completa.
- `core/` não inclui `<windows.h>`, nem cabeçalhos do Nexus, do ArcDPS ou do ImGui.
- Valores padrão configuráveis: `openerSkipWindow = 2`, `maxDeviations = 3`, `previewLength = 4`, `deviationFlashMs = 800`, `alacrityRechargeRate = 0.25` (recharge 25% mais rápido com alacrity; o valor muda com balanceamento, então fica nas opções).
- Pasta de dados: `<diretório do addon fornecido pelo Nexus>/rotations/` e `.../cache/`.

## Review Focus

1. **Skill fora da rotação** (dodge, consumível, special action key, skill de mecânica) → é ignorada, não conta como desvio e não mexe na fila. (Teste na Task 4.)
2. **Cast cancelado** (ArcDPS `CANCEL_CANCEL`) → não põe a skill em cooldown e não avança a abertura. `CANCEL_FIRE` conta como uso. (Testes nas Tasks 3 e 4.)
3. **Sair de combate, trocar de mapa ou recarregar a rotação no meio da luta** → o motor volta limpo para a abertura, sem fila presa. (Teste na Task 4.)
4. **Código ou JSON inválido colado da área de transferência** → mensagem de erro na janela de opções, sem crash. (Testes nas Tasks 2 e 6.)
5. **API do GW2 ou GitHub fora do ar** → o addon usa o cache; sem ícone, mostra o nome curto da skill; skill sem recharge conhecido = sem cooldown. (Testes nas Tasks 3 e 6.)

---

### Task 1: Esqueleto do build e DLL que carrega no Nexus

**Files:**
- Create: `addon/CMakeLists.txt`, `addon/CMakePresets.json` (preset `x64-release`, gerador VS 18)
- Create: `addon/third_party/nexus/Nexus.h`, `addon/third_party/arcdps/ArcDPS.h` (copiados dos repositórios oficiais, com a URL e o commit anotados em `addon/third_party/README.md`)
- Create: `addon/plugin/entry.cpp`
- Create: `addon/tests/main.cpp` (doctest)

**Interfaces:**
- Alvos CMake: `rc_core` (estática, `core/*.cpp`), `RotationCoach` (DLL, `plugin/*.cpp` + `rc_core`), `rc_tests` (executável, `tests/*.cpp` + `rc_core`).
- `entry.cpp` exporta `GetAddonDef()`. O nome "GW2 Rotation Coach" e a versão vêm do CMake. `Load(AddonAPI*)` guarda o ponteiro global da API, configura o contexto e o alocador do ImGui pelo que a API fornece e registra um render que, por enquanto, desenha uma janela "Rotation Coach loaded". `Unload` desfaz todos os registros.

- [ ] **Step 1: Verificar contra os cabeçalhos reais**, antes de escrever código, e registrar o resultado em `addon/third_party/README.md`:
  - a assinatura de `AddonDefinition`, a constante da versão da API e o campo de assinatura (ID) do addon;
  - as funções de eventos, render, data link, caminho do addon e texturas por URL;
  - o identificador do evento de combate local do ArcDPS repassado pelo Nexus e o layout do payload (`ev`, `src`, `dst`, `skillname`, `id`, `revision`);
  - o identificador do data link do MumbleLink e onde estão a profissão e a spec (JSON de identity);
  - a versão do ImGui que o Nexus usa.
- [ ] **Step 2:** `cmake --preset x64-release && cmake --build --preset x64-release` → gera `RotationCoach.dll` e `rc_tests.exe`.
- [ ] **Step 3:** `rc_tests.exe` → `[doctest] Status: SUCCESS!` (sem testes ainda).
- [ ] **Step 4: Verificação no jogo (pelo usuário):** copiar a DLL para `addons/` do GW2, abrir o jogo e confirmar que o Nexus lista o addon e mostra a janela.
- [ ] **Step 5:** Commit `feat(addon): build skeleton loading in Nexus`.

### Task 2: Modelo da rotação e código de compartilhamento (core)

**Files:**
- Create: `addon/core/rotation.hpp/.cpp`, `addon/core/share_code.hpp/.cpp`
- Test: `addon/tests/rotation_test.cpp`, `addon/tests/share_code_test.cpp`

**Interfaces:**
- Produces:
  ```cpp
  namespace rc {
  enum class CondType { WeaponSet, Buff, LastOf, SinceCast };
  enum class BuffOp { Present, Absent, Gte, Lte };
  struct Condition { CondType type; int set = 0; uint32_t buff = 0; BuffOp op{}; int stacks = 0;
                     std::vector<uint32_t> skills; uint32_t is = 0; uint32_t skill = 0; uint32_t minMs = 0; };
  struct Step { uint32_t skill; std::string note; bool optional = false; };
  struct Rule { uint32_t skill; std::vector<Condition> when; std::string note; };
  struct SkillOverride { std::optional<uint32_t> rechargeMs; std::string slot; std::string label; };
  enum class RestartOn { NewTarget, AfterPause, ExitCombat };
  struct Rotation { std::string name, profession, role, author; std::optional<uint32_t> eliteSpec;
                    std::unordered_map<uint32_t, SkillOverride> skills; std::vector<Step> opener;
                    std::vector<Rule> priority; uint32_t pauseAfterMs; std::vector<RestartOn> restartOn;
                    std::unordered_set<uint32_t> allSkills() const; };
  template<class T> using Result = std::variant<T, std::string /*erro legível*/>;
  Result<Rotation> parseRotation(std::string_view json);
  Result<Rotation> decodeShareCode(std::string_view code);
  }
  ```
  `parseRotation` faz as mesmas checagens do schema que importam para o addon: versão, campos obrigatórios e tipos de condição conhecidos. `allSkills()` = skills da abertura ∪ da prioridade ∪ de `lastOf.skills`.

- [ ] **Step 1: Testes que falham:**
  - `parses example rotation` (lê `schema/testdata/example.json` via caminho definido no CMake) → nome e contagem de passos batem.
  - `decodes shared test vector` (`schema/testdata/example.sharecode.txt`) → igual ao parse do JSON.
  - `share code ignores whitespace and newlines`.
  - `rejects newer formatVersion` → erro contém `"newer version"`.
  - `rejects unknown condition type`, `rejects missing prefix`, `rejects corrupted base64/deflate`: retornam string de erro e não lançam.
- [ ] **Step 2:** Build + `rc_tests` → FAIL.
- [ ] **Step 3:** Implementar com nlohmann_json (`parse(..., nullptr, false)` para não lançar) e `tinfl_decompress_mem_to_heap` do miniz sem a flag de cabeçalho zlib.
- [ ] **Step 4:** Build + `rc_tests` → PASS.
- [ ] **Step 5:** Commit `feat(addon): rotation model and share code`.

### Task 3: Eventos neutros, estado do player e cooldowns (core)

**Files:**
- Create: `addon/core/events.hpp`, `addon/core/player_state.hpp/.cpp`, `addon/core/cooldowns.hpp/.cpp`
- Test: `addon/tests/player_state_test.cpp`, `addon/tests/cooldowns_test.cpp`

**Interfaces:**
- Produces:
  ```cpp
  namespace rc {
  enum class EvKind { CastStart, CastFire /*cast concluído ou CANCEL_FIRE*/, CastCancel /*CANCEL_CANCEL*/,
                      WeaponSwap, BuffApply, BuffRemove, CombatEnter, CombatExit, DamageToTarget, MapChange };
  struct Event { EvKind kind; uint64_t timeMs; uint32_t skillId = 0; int32_t value = 0; uint64_t targetId = 0; };

  struct SkillInfoProvider { virtual std::optional<uint32_t> baseRechargeMs(uint32_t skill) const = 0; virtual ~SkillInfoProvider() = default; };

  class PlayerState {
   public:
    void onEvent(const Event&);
    int weaponSet() const;                       // 1 ou 2
    int buffStacks(uint32_t buff) const;
    std::optional<uint32_t> lastOf(const std::vector<uint32_t>& skills) const; // skill mais recente do grupo
    std::optional<uint64_t> lastCastMs(uint32_t skill) const;
    void reset();
  };

  class CooldownTracker {
   public:
    CooldownTracker(const SkillInfoProvider&, const Rotation&, double alacrityRate);
    void onEvent(const Event&, const PlayerState&);  // CastFire inicia o cooldown; CastStart/CastCancel não
    bool ready(uint32_t skill, uint64_t nowMs) const;
    uint32_t remainingMs(uint32_t skill, uint64_t nowMs) const;
    void reset();
  };
  }
  ```
  Recharge efetivo = override da rotação, senão API; ausente = 0. Com alacrity, o tempo restante avança a `(1 + alacrityRate)` × tempo real enquanto o buff está ativo. Implementar integrando por intervalos entre eventos BuffApply/BuffRemove da alacrity.

- [ ] **Step 1: Testes que falham:**
  - `weapon swap toggles set`, `buff stacks count apply/remove`, `lastOf returns most recent of group`.
  - `cooldown starts on CastFire not on CastStart`.
  - `CastCancel does not start cooldown`.
  - `skill without known recharge is always ready`.
  - `alacrity speeds recharge` (recharge 10000, alacrity o tempo todo, rate 0.25 → pronto em 8000 ms).
  - `alacrity for part of the window` (10000, alacrity só nos primeiros 4000 → pronto em 9000).
- [ ] **Step 2:** FAIL. **Step 3:** Implementar. **Step 4:** PASS.
- [ ] **Step 5:** Commit `feat(addon): player state and cooldown tracking`.

### Task 4: Motor de rotação (core)

**Files:**
- Create: `addon/core/engine.hpp/.cpp`
- Test: `addon/tests/engine_test.cpp`

**Interfaces:**
- Consumes: `Rotation`, `Event`, `PlayerState`, `CooldownTracker`, `SkillInfoProvider`
- Produces:
  ```cpp
  namespace rc {
  struct EngineConfig { uint32_t openerSkipWindow = 2, maxDeviations = 3, previewLength = 4, deviationFlashMs = 800; double alacrityRate = 0.25; };
  enum class Mode { Opener, Priority };
  struct Recommendation { std::vector<uint32_t> queue; Mode mode; bool paused; bool recentDeviation; };
  class RotationEngine {
   public:
    RotationEngine(Rotation, const SkillInfoProvider&, EngineConfig);
    void onEvent(const Event&);
    void tick(uint64_t nowMs);
    Recommendation current(uint64_t nowMs) const;
    void reset();          // volta para a abertura, limpa estado
  };
  }
  ```
- Regras que os testes fixam:
  - Só `CastFire` de skills em `rotation.allSkills()` move o motor. As demais são ignoradas.
  - **Abertura:** skill = passo esperado → avança. Skill = um dos próximos `openerSkipWindow` passos → pula até ele. Os passos pulados não voltam na abertura e reaparecem pela prioridade se tiverem regra. Outra skill da rotação → desvio (`recentDeviation` por `deviationFlashMs`). Ao chegar a `maxDeviations` desvios ou ao fim da abertura → `Mode::Priority`. Passos `optional` são pulados sem contar desvio.
  - **Prioridade:** `queue[0]` = primeira regra com todas as condições verdadeiras e skill pronta. Se nenhuma estiver pronta, a de menor `remainingMs`. `queue[1..]` = simulação curta: assume que o player usa `queue[0]` agora e repete o mesmo cálculo com cooldowns e `lastOf` atualizados, sem repetir skill em cooldown.
  - **Pausa:** sem `DamageToTarget` por `pauseAfterMs`, ou `CombatExit` → `paused = true`. Ao voltar o dano depois da pausa: reinicia a abertura se `AfterPause` estiver em `restartOn`. Dano em `targetId` novo com `NewTarget` → reinicia a abertura. `CombatExit` com `ExitCombat`, ou `MapChange` → `reset()`.

- [ ] **Step 1: Testes que falham** (rotação sintética de 4 skills e provider falso):
  - `follows opener step by step`.
  - `skips ahead within window`.
  - `out-of-window rotation skill counts as deviation and flashes`.
  - `switches to priority after maxDeviations`.
  - `switches to priority at end of opener`.
  - `ignores skills not in rotation` (dodge/consumível não muda a fila nem conta desvio).
  - `cancelled cast does not advance opener`.
  - `priority picks first ready rule respecting conditions` (buff, weaponSet, lastOf, sinceCast).
  - `when nothing ready, shows soonest`.
  - `preview has previewLength entries and no skill on cooldown repeats`.
  - `pauses after pauseAfterMs without damage`, `restarts opener after pause`, `restarts opener on new target`.
  - `combat exit and map change reset cleanly` (depois de `reset`, `queue[0]` é o 1º passo da abertura).
- [ ] **Step 2:** FAIL. **Step 3:** Implementar. **Step 4:** PASS.
- [ ] **Step 5:** Commit `feat(addon): rotation engine with recovery`.

### Task 5: Adaptador ArcDPS e spec pelo MumbleLink (plugin)

**Files:**
- Create: `addon/plugin/arc_adapter.hpp/.cpp`, `addon/plugin/mumble_spec.hpp/.cpp`
- Test: `addon/tests/arc_adapter_test.cpp` (o adaptador é testável porque recebe as structs do ArcDPS por valor)

**Interfaces:**
- Produces:
  - `std::optional<rc::Event> rc::plugin::translate(const cbtevent& ev, const ag* src, const ag* dst, uint64_t selfInstId)`.
    - Ativação `ACTV_START` → `CastStart`; `ACTV_RESET` e `CANCEL_FIRE` → `CastFire`; `CANCEL_CANCEL` → `CastCancel`. O ArcDPS não marca a conclusão normal de cast instantâneo: se a skill não recebe `CANCEL_*` ou `RESET` até a próxima ativação, o adaptador emite `CastFire` no início seguinte. Confirmar com eventos reais na Step 5 e ajustar.
    - Statechange `WEAPSWAP` → `WeaponSwap` (`value` = conjunto). `ENTERCOMBAT`/`EXITCOMBAT` → `CombatEnter`/`CombatExit`.
    - Aplicação/remoção de buff no próprio player → `BuffApply`/`BuffRemove`.
    - Dano direto ou condição causado pelo player num não-amigo → `DamageToTarget` com `targetId = dst->id`.
    - Eventos que não vêm do próprio player → `nullopt`.
  - `struct SpecInfo { std::string profession; std::optional<uint32_t> eliteSpec; }; std::optional<SpecInfo> readSpec(const void* mumbleLinkData)`. Faz o parse do JSON de identity e converte o número da profissão do MumbleLink (1 Guardian, 2 Warrior, 3 Engineer, 4 Ranger, 5 Thief, 6 Elementalist, 7 Mesmer, 8 Necromancer, 9 Revenant) para o nome usado em `meta.profession`. A spec só vira `eliteSpec` se for elite; senão fica vazia. Testes: `readSpec maps profession number to name` e `core spec yields empty eliteSpec`.
- `entry.cpp` assina o evento do ArcDPS, traduz e repassa para o `RotationEngine` ativo. O tempo de cada evento vem do relógio monotônico.

- [ ] **Step 1: Testes que falham:** um teste por regra de tradução acima, mais `ignores events from other agents`.
- [ ] **Step 2:** FAIL. **Step 3:** Implementar. **Step 4:** PASS.
- [ ] **Step 5: Verificação no jogo (pelo usuário):** modo debug nas opções que lista os últimos 30 eventos traduzidos. No golem, usar skills instantâneas, de cast, canceladas, trocar de arma e entrar e sair de combate, e conferir a lista.
- [ ] **Step 6:** Commit `feat(addon): ArcDPS adapter and spec detection`.

### Task 6: Loja de rotações, dados de skills e atualização

**Files:**
- Create: `addon/plugin/rotation_store.hpp/.cpp`, `addon/plugin/skill_db.hpp/.cpp`, `addon/plugin/http.hpp/.cpp` (WinHTTP, GET síncrono numa thread de fundo)
- Test: `addon/tests/rotation_store_test.cpp` (sobre diretórios temporários; HTTP injetado como função)

**Interfaces:**
- Produces:
  - `class RotationStore { explicit RotationStore(std::filesystem::path dir, HttpGet get); std::vector<StoredRotation> list() const; std::vector<StoredRotation> forSpec(const std::string& profession, std::optional<uint32_t> eliteSpec) const; rc::Result<StoredRotation> importCode(std::string_view code); UpdateReport updateFromIndex(const std::string& baseUrl); }`. `StoredRotation { std::filesystem::path file; rc::Rotation rotation; }`. `UpdateReport { int added, updated, failed; std::string error; }`.
  - `class SkillDb : public rc::SkillInfoProvider { explicit SkillDb(std::filesystem::path cacheDir, HttpGet get); void ensure(const std::unordered_set<uint32_t>& ids); std::optional<uint32_t> baseRechargeMs(uint32_t) const override; std::string iconUrl(uint32_t) const; std::string shortName(uint32_t) const; }`. Usa cache em `cache/skills.json` e busca na API do GW2 só os IDs que faltam.
  - `using HttpGet = std::function<std::optional<std::string>(const std::string& url)>;`
- `importCode` grava em `rotations/imported/<nome-sanitizado>.json`.

- [ ] **Step 1: Testes que falham:**
  - `lists valid files and skips invalid ones with error`.
  - `forSpec filters by profession and eliteSpec` (rotação com `eliteSpec` vazio só casa com spec core).
  - `importCode writes file and rejects bad code with message`.
  - `update adds new and updates changed rotations from index`.
  - `update with HTTP failure keeps existing files and reports error`.
  - `SkillDb uses cache when HTTP fails`.
  - `SkillDb fetches only missing ids`.
- [ ] **Step 2:** FAIL. **Step 3:** Implementar. **Step 4:** PASS.
- [ ] **Step 5:** Commit `feat(addon): rotation store, skill db and updates`.

### Task 7: Interface no jogo (faixa de skills e opções) + i18n

**Files:**
- Create: `addon/plugin/ui_queue.hpp/.cpp`, `addon/plugin/ui_options.hpp/.cpp`, `addon/plugin/settings.hpp/.cpp` (JSON em `settings.json`), `addon/plugin/i18n.hpp/.cpp` (tabelas EN e PT-BR)
- Test: `addon/tests/settings_i18n_test.cpp`

**Interfaces:**
- Consumes: `RotationEngine::current`, `SkillDb::iconUrl/shortName`, `RotationStore`, `SpecInfo`.
- `Settings { float posX, posY, scale = 1.0f, opacity = 1.0f; bool hideOutOfCombat = true; bool debugEvents = false; bool soundOnDeviation = false /*som curto do sistema via PlaySound ao desviar*/; std::string language /*"en"|"pt-BR"*/; std::string selectedRotation; std::map<std::string,std::string> slotLabels /*slot → texto da tecla*/; rc::EngineConfig engine; }`. Load/save tolera arquivo ausente ou corrompido e volta ao padrão.
- **Faixa:** ícone grande para `queue[0]` com o rótulo da tecla por baixo (`slotLabels[slot]`, com o slot vindo do override da rotação ou da API), seguido de `previewLength - 1` ícones menores. Borda vermelha enquanto `recentDeviation`, esmaecida quando `paused`. Sem ícone carregado, mostra o nome curto. A janela não tem decoração, é arrastável com o Nexus aberto e escondida quando não há rotação para a spec atual.
- **Opções** (janela do Nexus): rotação ativa (filtrada pela spec), "Import from clipboard", "Update from community", mapeamento de teclas por slot, escala/opacidade/esconder fora de combate, valores do motor, idioma, debug de eventos. Erros aparecem em texto vermelho na própria janela.
- Keybind do Nexus para mostrar/esconder a faixa.

- [ ] **Step 1: Testes que falham:** `settings round-trip`, `corrupted settings falls back to defaults`, `en and pt-BR tables have same keys`.
- [ ] **Step 2:** FAIL. **Step 3:** Implementar. **Step 4:** PASS.
- [ ] **Step 5: Verificação no jogo (pelo usuário):** carregar a rotação de exemplo pelo código, conferir no golem que a faixa segue a abertura, passa para a prioridade, fica vermelha num desvio, esmaece sem dano e reinicia ao voltar ao alvo. Depois, uma luta real de fractal ou strike.
- [ ] **Step 6:** Commit `feat(addon): in-game queue UI and options`.

### Task 8: Empacotamento e release

**Files:**
- Create: `.github/workflows/addon.yml`, `addon/README.md` (instalação, requisito do ArcDPS, aviso de que o addon só mostra informação)

- [ ] **Step 1:** Workflow em `windows-latest`: configurar com CMake, compilar `x64-release`, rodar `rc_tests` e, em tag `v*`, anexar `RotationCoach.dll` a um GitHub Release.
- [ ] **Step 2:** Build local e `rc_tests` → PASS.
- [ ] **Step 3:** Commit `ci: build and release addon`. (Criar a tag, publicar e listar na biblioteca do Raidcore ficam para o usuário decidir.)
