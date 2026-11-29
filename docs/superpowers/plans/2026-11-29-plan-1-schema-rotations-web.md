# Plano 1 — Schema, Repositório de Rotações e Editor Web

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Formato de rotação definido em JSON Schema, repositório comunitário validado por CI e editor web estático (GitHub Pages) que monta, importa de log, pré-visualiza e exporta rotações.

**Architecture:** Monorepo. `schema/rotation.schema.json` é a fonte única do formato; o editor (`web/`, Vite + React + TS) valida contra ele com Ajv; scripts Node em `web/scripts/` validam `rotations/` e geram `rotations/index.json`; o workflow do Pages publica `web/dist` com uma cópia de `rotations/` em `/rotations/`, que é de onde addon e galeria baixam.

**Tech Stack:** Node 24, Vite, React 18, TypeScript (strict), Vitest, Ajv (draft 2020-12), `@testing-library/react`, GitHub Actions.

**Spec:** `docs/superpowers/specs/2026-11-29-gw2-rotation-coach-design.md`

**Plano irmão:** `docs/superpowers/plans/2026-11-29-plan-2-nexus-addon.md` (consome o formato e o código de compartilhamento definidos aqui).

## Global Constraints

- O addon/editor **só mostra informação**; nada no projeto gera input para o jogo.
- Skills, specs e buffs sempre por **ID numérico da API oficial do GW2**.
- Código de compartilhamento: prefixo exato `GW2RC1:` + base64url **sem padding** de **deflate raw (sem cabeçalho zlib)** do JSON em UTF-8.
- `formatVersion` atual = `1`. Leitores rejeitam versão maior que a suportada com mensagem clara.
- Interface em inglês por padrão, tradução PT-BR completa desde o início.
- Editor 100% estático (sem backend).
- Licença MIT; nome "GW2 Rotation Coach".
- Base pública: `https://<owner>.github.io/gw2-rotation-coach/` — constante única `PUBLIC_BASE` em `web/src/config.ts`.

## Review Focus

1. **Código colado com espaços/quebras de linha ou sem o prefixo** → o import tolera espaços e quebras de linha; sem prefixo ou corrompido mostra erro legível, sem travar. (Teste na Task 2.)
2. **JSON do Elite Insights de outra versão, sem `rotation` ou com vários players** → o import lista os players disponíveis; player sem rotação gera erro claro. (Teste na Task 5.)
3. **Rotação com `formatVersion` maior que 1** (feita por editor mais novo) → recusada com a mensagem "made with a newer version". (Teste na Task 2.)
4. **API do GW2 fora do ar ou lenta** → o editor mostra erro e permite tentar de novo; rotação já carregada continua editável com IDs/nomes do arquivo. (Teste na Task 4.)
5. **Skill sem recharge na API** (auto-ataque, attunement) → a pré-visualização trata como sem cooldown, sem `NaN`. (Teste na Task 6.)

---

### Task 1: Repositório, schema e modelo TypeScript

**Files:**
- Create: `.gitignore`, `LICENSE` (MIT), `README.md` (curto, EN), `schema/rotation.schema.json`
- Create: `web/` (Vite React TS via `npm create vite@latest web -- --template react-ts`), `web/vitest.config.ts`
- Create: `web/src/model/rotation.ts`, `web/src/model/validate.ts`
- Test: `web/src/model/validate.test.ts`, `rotations/elementalist/weaver/example-power-weaver.json` (fixture válida, também serve de primeira rotação de exemplo)

**Interfaces:**
- Produces (`web/src/model/rotation.ts`):
  ```ts
  export const FORMAT_VERSION = 1;
  export type Slot = "weapon1"|"weapon2"|"weapon3"|"weapon4"|"weapon5"|"heal"
    |"utility1"|"utility2"|"utility3"|"elite"
    |"profession1"|"profession2"|"profession3"|"profession4"|"profession5";
  export type Role = "power-dps"|"condi-dps"|"quick-dps"|"alac-dps"|"heal-quick"|"heal-alac";
  export type Condition =
    | { type: "weaponSet"; set: 1 | 2 }
    | { type: "buff"; buff: number; op: "present"|"absent"|">="|"<="; stacks?: number }
    | { type: "lastOf"; skills: number[]; is: number }   // attunement/kit/forma ativa
    | { type: "sinceCast"; skill: number; minMs: number };
  export interface Step { skill: number; note?: string; optional?: boolean }
  export interface Rule { skill: number; when?: Condition[]; note?: string }
  export interface SkillOverride { rechargeMs?: number; slot?: Slot; label?: string }
  export interface PhaseRules { pauseAfterMs: number; restartOpenerOn: ("newTarget"|"afterPause"|"exitCombat")[] }
  export interface Rotation {
    formatVersion: 1;
    meta: { name: string; profession: string; eliteSpec: number | null; role: Role;
            author: string; source?: string; gameBuild?: number; updated: string /* YYYY-MM-DD */ };
    skills?: Record<string, SkillOverride>;   // chave = ID da skill em string
    opener: Step[];
    priority: Rule[];
    phaseRules: PhaseRules;
  }
  ```
- Produces (`web/src/model/validate.ts`): `validateRotation(data: unknown): { ok: true; rotation: Rotation } | { ok: false; errors: string[] }`
- Nota de design: o campo `context` do spec foi substituído pela condição `lastOf` (cobre attunement, kit e forma de forma genérica) e por `weaponSet`.

- [ ] **Step 1:** `git init`, `.gitignore` (node_modules, dist, build, `addon/out`), LICENSE, README; criar `web/` com Vite e instalar `vitest ajv @testing-library/react jsdom`.
- [ ] **Step 2: Testes que falham** em `validate.test.ts`:
  - `accepts example rotation` — fixture de exemplo → `ok === true`.
  - `rejects newer formatVersion` — `formatVersion: 2` → `ok === false` e `errors[0]` contém `"newer version"`.
  - `rejects unknown condition type` — `{type:"foo"}` em `priority[0].when` → `ok === false`.
  - `rejects missing opener and priority` → `ok === false`.
  - `requires pauseAfterMs >= 0` → `-1` falha.
- [ ] **Step 3:** Rodar `npm --prefix web test -- --run` → FAIL.
- [ ] **Step 4:** Escrever `schema/rotation.schema.json` (draft 2020-12, `additionalProperties: false` em todos os objetos, enums iguais aos tipos acima, `formatVersion: {const: 1}`) e `validateRotation` com Ajv importando o schema por caminho relativo (`../../../schema/rotation.schema.json`). Checar `formatVersion > 1` **antes** do Ajv para gerar a mensagem `"Rotation was made with a newer version (formatVersion N)."`.
- [ ] **Step 5:** Rodar os testes → PASS.
- [ ] **Step 6:** Commit `feat: rotation schema and TS model`.

### Task 2: Código de compartilhamento

**Files:**
- Create: `web/src/model/shareCode.ts`
- Test: `web/src/model/shareCode.test.ts`

**Interfaces:**
- Consumes: `Rotation`, `validateRotation` (Task 1)
- Produces: `encodeShareCode(r: Rotation): Promise<string>`; `decodeShareCode(code: string): Promise<{ ok: true; rotation: Rotation } | { ok: false; errors: string[] }>`; `SHARE_PREFIX = "GW2RC1:"`
- Este formato é lido pelo addon (Plano 2, Task 2) — **vetor de teste compartilhado:** salvar o código da rotação de exemplo em `schema/testdata/example.sharecode.txt` e o JSON canônico em `schema/testdata/example.json`.

- [ ] **Step 1: Testes que falham:**
  - `round-trips example rotation` — `decode(encode(r))` deep-equals `r`.
  - `starts with prefix and is url-safe` — casa `/^GW2RC1:[A-Za-z0-9_-]+$/`.
  - `tolerates surrounding whitespace and line breaks` — `"  " + code.slice(0,20) + "\n" + code.slice(20) + "\n"` decodifica.
  - `rejects missing prefix` → `errors[0]` contém `"GW2RC1:"`.
  - `rejects corrupted payload` → `ok === false`, sem exceção.
  - `matches shared test vector` — decodificar `schema/testdata/example.sharecode.txt` deep-equals `schema/testdata/example.json`.
- [ ] **Step 2:** Rodar → FAIL.
- [ ] **Step 3:** Implementar com `CompressionStream("deflate-raw")` / `DecompressionStream("deflate-raw")`; remover todo whitespace antes de decodificar; validar com `validateRotation` depois do JSON.parse. Gerar os arquivos de `schema/testdata/` com um script único `web/scripts/make-testvector.ts`.
- [ ] **Step 4:** Rodar → PASS.
- [ ] **Step 5:** Commit `feat: GW2RC1 share code`.

### Task 3: Rotações da comunidade + CI

**Files:**
- Create: `web/scripts/rotations.ts` (CLI: `check` e `index`), `rotations/README.md` (como contribuir, EN + PT-BR)
- Create: `.github/workflows/rotations.yml`
- Test: `web/scripts/rotations.test.ts`

**Interfaces:**
- Consumes: `validateRotation`
- Produces: `rotations/index.json`:
  ```ts
  interface RotationIndex { generated: string; rotations: { path: string; name: string; profession: string;
    eliteSpec: number | null; role: Role; author: string; updated: string }[] }
  ```
  `path` relativo a `rotations/` com `/` (ex.: `elementalist/weaver/example-power-weaver.json`). Lido pela galeria (Task 7) e pelo addon (Plano 2).
- Funções exportadas: `checkRotations(dir: string): string[]` (lista de erros `"<path>: <erro>"`), `buildIndex(dir: string): RotationIndex`.

- [ ] **Step 1: Testes que falham** (com diretórios temporários):
  - `check passes on valid tree` → `[]`.
  - `check reports file path and error for invalid file`.
  - `check rejects file not under <profession>/<spec>/` (arquivo solto na raiz de `rotations/`).
  - `index lists every rotation sorted by profession, spec, name` e não inclui `index.json` nem `README.md`.
- [ ] **Step 2:** Rodar → FAIL.
- [ ] **Step 3:** Implementar; scripts npm `rotations:check` e `rotations:index` (via `tsx`).
- [ ] **Step 4:** Workflow `rotations.yml`: em PR e push que tocam `rotations/**` ou `schema/**` roda `rotations:check`; em push na `main` roda `rotations:index` e comita `rotations/index.json` se mudou.
- [ ] **Step 5:** Rodar testes → PASS; `npm --prefix web run rotations:check` → sem erros.
- [ ] **Step 6:** Commit `feat: community rotations validation and index`.

### Task 4: Cliente da API do GW2

**Files:**
- Create: `web/src/gw2api/client.ts`, `web/src/config.ts`
- Test: `web/src/gw2api/client.test.ts` (fetch mockado)

**Interfaces:**
- Produces:
  ```ts
  export interface SkillInfo { id: number; name: string; icon: string; slot?: string;
    rechargeMs?: number; professions: string[]; weaponType?: string; attunement?: string }
  export interface SpecInfo { id: number; name: string; profession: string; elite: boolean; icon: string }
  export function getProfessions(): Promise<string[]>;
  export function getEliteSpecs(profession: string): Promise<SpecInfo[]>;
  export function getProfessionSkills(profession: string): Promise<SkillInfo[]>; // via /v2/professions/:id (skills + weapons.*.skills) → /v2/skills?ids= em lotes de 200
  export function getSkills(ids: number[]): Promise<Map<number, SkillInfo>>;
  ```
  `rechargeMs` = fato `{type:"Recharge"}` × 1000; ausente se não houver. Cache em memória e em `localStorage` por 24h (try/catch em todo acesso).
- `config.ts`: `PUBLIC_BASE`, `GW2_API = "https://api.guildwars2.com/v2"`.

- [ ] **Step 1: Testes que falham:**
  - `maps Recharge fact to rechargeMs` (fato `value: 20` → `20000`).
  - `skill without Recharge fact has rechargeMs undefined`.
  - `batches ids in chunks of 200` (450 ids → 3 chamadas).
  - `rejects with readable error when API fails` (fetch 503 → erro com `"GW2 API"` na mensagem).
  - `works when localStorage throws`.
- [ ] **Step 2:** Rodar → FAIL. **Step 3:** Implementar. **Step 4:** Rodar → PASS.
- [ ] **Step 5:** Commit `feat: GW2 API client`.

### Task 5: Importar log do Elite Insights → rascunho

**Files:**
- Create: `web/src/importLog/eiParser.ts`, `web/src/importLog/dpsReport.ts`
- Test: `web/src/importLog/eiParser.test.ts`, fixture `web/src/importLog/fixtures/ei-small.json` (trecho mínimo escrito à mão no formato do EI: `players[].name/profession/rotation[].id/skills[].castTime/duration`, `skillMap["s<ID>"].autoAttack`)

**Interfaces:**
- Consumes: `Rotation`, `SkillInfo`/`getSkills`
- Produces:
  ```ts
  export interface EiPlayerSummary { index: number; name: string; profession: string; hasRotation: boolean }
  export function listPlayers(ei: unknown): EiPlayerSummary[];
  export function draftFromLog(ei: unknown, playerIndex: number,
     opts: { openerWindowMs: number /* padrão 10000 */ },
     apiRecharge: Map<number, number | undefined>): Rotation;
  export function fetchDpsReport(permalink: string): Promise<unknown>; // GET https://dps.report/getJson?permalink=<url>
  ```
- Heurística (o que os testes fixam):
  1. Achatar casts de `rotation[]` ordenados por `castTime`; descartar IDs ≤ 0 (troca de arma/dodge do EI) e IDs que não são da profissão.
  2. `opener` = casts com `castTime - primeiroCast < openerWindowMs`, na ordem.
  3. `priority` = skills distintas usadas após a janela; ordem por recharge efetivo **decrescente**; skills com `skillMap.autoAttack === true` vão para o fim; empate → mais usada primeiro.
  4. Recharge efetivo estimado = menor intervalo entre casts consecutivos da skill; gravar em `skills[id].rechargeMs` **só** se a API tem recharge e a estimativa é menor que 95% dele.
  5. `meta.source` = permalink quando houver; `phaseRules = { pauseAfterMs: 3000, restartOpenerOn: ["afterPause","newTarget"] }`; `meta.eliteSpec = null` (o usuário escolhe no editor se o EI não trouxer).

- [ ] **Step 1: Testes que falham:**
  - `listPlayers marks player without rotation`.
  - `opener contains casts inside window in order`.
  - `priority puts autoattack last and long cooldowns first`.
  - `writes recharge override only when shorter than API`.
  - `draft passes validateRotation`.
  - `throws readable error for player without rotation` (mensagem contém `"no rotation"`).
- [ ] **Step 2:** Rodar → FAIL. **Step 3:** Implementar. **Step 4:** Rodar → PASS.
- [ ] **Step 5: Verificação manual de CORS:** no navegador, em `npm --prefix web run dev`, chamar `fetchDpsReport` com um permalink real. Se bloquear por CORS, a UI (Task 7) esconde o campo de link e deixa só o upload de arquivo; registrar o resultado no README.
- [ ] **Step 6:** Commit `feat: draft rotation from Elite Insights log`.

### Task 6: Simulador de pré-visualização

**Files:**
- Create: `web/src/sim/preview.ts`
- Test: `web/src/sim/preview.test.ts`

**Interfaces:**
- Consumes: `Rotation`, recharge da API
- Produces: `simulate(r: Rotation, apiRecharge: Map<number, number|undefined>, opts?: { steps?: number /*20*/; castMs?: number /*1000*/ }): { skill: number; atMs: number; phase: "opener"|"priority" }[]`
- Simplificação do motor do addon (só para pré-visualizar): cada cast dura `castMs`; abertura em ordem; depois, primeira regra da prioridade fora de cooldown. Condições `buff` e `weaponSet` são consideradas verdadeiras; `lastOf` usa o último cast simulado; `sinceCast` usa o tempo simulado. Recharge = override da rotação ou API; ausente = 0. Se nada estiver disponível, avança o tempo até o próximo cooldown acabar.

- [ ] **Step 1: Testes que falham:**
  - `plays opener in order then priority`.
  - `respects cooldowns` (skill com 5000 ms não se repete antes de 5000 ms).
  - `skill without recharge is treated as no cooldown` (sem `NaN` em `atMs`).
  - `lastOf condition follows simulated casts`.
  - `advances time when everything is on cooldown`.
- [ ] **Step 2:** Rodar → FAIL. **Step 3:** Implementar. **Step 4:** Rodar → PASS.
- [ ] **Step 5:** Commit `feat: rotation preview simulator`.

### Task 7: Interface do editor + i18n

**Files:**
- Create: `web/src/i18n/{index.ts,en.ts,pt-BR.ts}`, `web/src/state/useRotation.ts`
- Create: `web/src/components/{SpecPicker,SkillPalette,OpenerEditor,PriorityEditor,ConditionEditor,PreviewPanel,ImportPanel,ExportPanel,Gallery}.tsx`, `web/src/App.tsx`, `web/src/styles.css`
- Test: `web/src/App.test.tsx`

**Interfaces:**
- Consumes: tudo das Tasks 1–6.
- `useRotation()` → `{ rotation: Rotation; setMeta; addOpenerStep(skill); moveOpenerStep(from,to); removeOpenerStep(i); addRule(skill); moveRule(from,to); updateRule(i, rule); removeRule(i); load(r: Rotation) }`; rascunho salvo em `localStorage` (try/catch).
- `t(key)` com idioma escolhido por `navigator.language` (pt → PT-BR) e seletor manual; chaves iguais nos dois arquivos (teste garante).
- Layout: topo com SpecPicker + idioma; esquerda SkillPalette (ícones agrupados por slot/arma, clique adiciona); centro abas Abertura / Prioridade (arrastar para reordenar com HTML5 drag-and-drop nativo + botões ↑↓ para acessibilidade); direita PreviewPanel (faixa de ícones como no jogo). Barra inferior: Importar (código, `.json`, link dps.report, arquivo EI), Exportar (copiar código, baixar `.json`), Galeria (lê `PUBLIC_BASE + "rotations/index.json"`, abre a rotação no editor, filtro por profissão e papel, e link "Submit to community" para `rotations/README.md` no GitHub).
- Layout responsivo; em tela estreita as três colunas viram abas.

- [ ] **Step 1: Testes que falham:**
  - `en and pt-BR have the same keys`.
  - `importing a share code loads the rotation into the editor` (cola o código de `schema/testdata` → nome aparece).
  - `invalid share code shows error message` (texto da tradução).
  - `export produces a code that decodes to the current rotation`.
  - `API failure shows retry button` (fetch mockado falhando).
- [ ] **Step 2:** Rodar → FAIL. **Step 3:** Implementar. **Step 4:** Rodar → PASS.
- [ ] **Step 5: Verificação visual:** `npm --prefix web run dev`, abrir no navegador do app, montar uma rotação de Weaver, importar a rotação de exemplo pela galeria local, exportar e reimportar; conferir a 375 px de largura.
- [ ] **Step 6:** Commit `feat: rotation editor UI with EN/PT-BR`.

### Task 8: Publicação no GitHub Pages

**Files:**
- Create: `.github/workflows/pages.yml`
- Modify: `web/vite.config.ts` (`base: "/gw2-rotation-coach/"`)

- [ ] **Step 1:** Workflow: em push na `main`, `npm ci && npm test -- --run && npm run build` em `web/`, copia `rotations/` para `web/dist/rotations/`, publica com `actions/upload-pages-artifact` + `actions/deploy-pages`.
- [ ] **Step 2:** `npm --prefix web run build` local → sem erros; `npx vite preview` serve `/gw2-rotation-coach/` e `/gw2-rotation-coach/rotations/index.json`.
- [ ] **Step 3:** Commit `ci: publish editor to GitHub Pages`. (Criar o repositório no GitHub e o push ficam para o usuário confirmar.)
