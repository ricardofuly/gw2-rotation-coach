# GW2 Rotation Coach — Design

Data: 2026-11-29
Status: rascunho para aprovação

## 1. Intenção

Um addon público para o **Nexus** (Guild Wars 2) que ajuda o player a seguir a
rotação de skills de builds de referência da comunidade **em luta real** (raid,
fractal, strike, etc.), mostrando de forma clara qual skill usar agora e as
próximas, e que, quando o player sai da rotação, recalcula o caminho de volta em
vez de só acusar o erro.

Junto com o addon vem um **editor web estático** (GitHub Pages) onde qualquer
player monta ou ajusta uma rotação — inclusive gerando um rascunho a partir de
um log de benchmark — e exporta para usar no jogo, e um **repositório
comunitário** de rotações que o addon baixa.

### Por quê
Aprender e manter uma rotação de benchmark é difícil; os guias são texto e
vídeo, fora do jogo. Em luta real ninguém segue a sequência exata do golem, então
o player precisa de orientação que se adapte ao que realmente aconteceu.

## 2. Objetivos, não-objetivos, anti-objetivos

**Objetivos**
- Mostrar a próxima skill e uma prévia das 3–4 seguintes, com ícone e tecla.
- Funcionar em luta real: pausar no downtime, reiniciar abertura em nova fase,
  reorganizar a fila quando o player desvia.
- Suportar dezenas de builds sem trabalho manual pesado a cada patch.
- Permitir que qualquer player crie/ajuste rotação pelo navegador e exporte.

**Não-objetivos**
- Medidor de DPS, análise pós-luta, ou substituir o ArcDPS / Elite Insights.
- Gerenciar equipamento, traits ou templates de build.
- Suporte a PvP/WvW (pode vir depois; o foco é PvE instanciado).

**Anti-objetivos (falha mesmo que "funcione")**
- O addon apertar qualquer tecla ou automatizar input — viola as regras da
  ArenaNet. Ele só **mostra** informação.
- Ficar "gritando erro" a cada desvio legítimo (dodge, mecânica, movimento).
- Exigir que alguém reescreva rotações à mão a cada patch para não quebrar.
- Copiar conteúdo de Snow Crows / Hardstuck / MetaBattle sem permissão.

## 3. Restrições

- **Nexus (Raidcore)**: addon é uma DLL nativa; UI via ImGui fornecido pelo
  Nexus; keybinds, texturas, eventos e MumbleLink via API do Nexus.
- **ArcDPS obrigatório**: única fonte aceita pela comunidade de quais skills o
  player usou (eventos de combate locais repassados pelo Nexus). Inclui
  ativação/cancelamento de skill, buffs aplicados/removidos, troca de arma e
  entrada/saída de combate.
- **Sem informação de recurso**: ArcDPS não dá adrenalina, initiative, life
  force, etc. Builds que dependem disso terão recomendação aproximada.
- **Sem barra de skills**: o jogo não expõe quais skills estão na barra. O addon
  infere o contexto (arma ativa, attunement, kit) a partir dos eventos.
- **Cooldown é estimado**: recharge base da API oficial do GW2 + alacrity
  observada nos buffs; reduções por trait vêm do arquivo de rotação.
- **Editor só estático**: GitHub Pages, sem backend. Tudo roda no navegador.
- **Dados de skill**: API oficial do GW2 (`/v2/skills`, `/v2/specializations`,
  `/v2/professions`) para nomes, ícones, slot e recharge.

## 4. Abordagens consideradas

1. **Gerar rotação a partir de logs de benchmark** (dps.report / JSON do Elite
   Insights): escala e acompanha o meta, mas prioridade deduzida de log é
   aproximada e perde condições ("com 10 de might", "guarde para fase 2").
2. **Arquivos de rotação escritos pela comunidade** (formato próprio, repo no
   GitHub, editor web): preciso e expressivo, mas depende de mantenedores.
3. **Raspar os sites de build**: descartado — frágil, texto livre, e usar o
   conteúdo sem permissão queima a relação com a comunidade.

**Escolhido: 1 + 2.** O conversor de logs gera um rascunho; uma pessoa revisa no
editor web e adiciona condições; o repositório no GitHub é a fonte oficial que o
addon baixa. O player também pode montar a sua própria e exportar.

## 5. Arquitetura

```
 dps.report log ──► [Editor Web (GitHub Pages)] ──► arquivo .json / código de compartilhamento
                         ▲          │                         │
       API oficial GW2 ──┘          │ PR                      ▼
                                    ▼                  [Addon Nexus no jogo]
                       [Repo comunitário rotations/] ──►  (baixa índice + arquivos)
                                                             ▲
                                              ArcDPS (eventos de combate via Nexus)
```

Quatro partes num único repositório `gw2-rotation-coach`:

```
addon/      DLL C++ para o Nexus
web/        editor estático (GitHub Pages)
rotations/  rotações da comunidade (+ index.json gerado por CI)
schema/     JSON Schema do formato de rotação (fonte única de verdade)
docs/
```

### 5.1 Formato de rotação (`schema/rotation.schema.json`)

JSON versionado. Todas as skills por **ID da API do GW2**.

- `formatVersion`
- `meta`: nome, profissão, elite spec (ID), papel (dps power/condi, quick,
  alac, heal), autor, fonte (URL do log/guia), build do jogo em que foi feita,
  data.
- `skills`: dicionário opcional de overrides por skill —
  `rechargeMs` efetivo (traits), `slot` (se a API não bastar), apelido.
- `context`: conjuntos de arma / attunements / kits usados, para a engine
  saber o que está disponível.
- `opener`: lista ordenada de passos `{ skill, note?, optional? }`.
- `priority`: lista ordenada de regras
  `{ skill, when?: Condition[], note? }`. Condições iniciais:
  `offCooldown` (implícita), `weaponSet`, `attunement`/`kit` ativo,
  `buff present/absent`, `buff stacks >= / <=` (buffs próprios),
  `sinceCast(skill) >= ms`. Conjunto pequeno no MVP, extensível por versão.
- `phaseRules`: quando reiniciar a abertura (nova fase detectada, alvo trocado,
  saída de combate) e tempo de pausa no downtime.

**Código de compartilhamento**: `GW2RC1:` + base64url(deflate(JSON)). Cabe na
área de transferência; o addon importa com um botão "Importar da área de
transferência".

### 5.2 Addon Nexus (`addon/`)

- **Entrada de eventos**: assina os eventos de combate locais do ArcDPS via
  Nexus. Filtra só eventos do próprio player: ativação de skill (início,
  completa, cancelada), troca de arma, buffs próprios, combate on/off, e dano no
  alvo (para detectar downtime).
- **Estado do personagem**: profissão e elite spec via MumbleLink (seleciona
  automaticamente as rotações compatíveis); arma/attunement/kit atual inferidos
  dos eventos; tabela de cooldown estimado por skill (última ativação +
  recharge efetivo, acelerado enquanto alacrity estiver ativa).
- **Engine de rotação**
  - *Modo abertura*: cursor na sequência. Skill usada = passo esperado →
    avança. Skill usada = um passo adiante dentro de uma janela pequena → pula
    até ele (os pulados que ainda importam voltam pela prioridade). Skill fora
    da abertura → conta como desvio; após N desvios ou ao fim da abertura →
    modo prioridade.
  - *Modo prioridade*: próxima skill = primeira regra cujas condições valem e
    cuja skill está fora de cooldown. A prévia das 3–4 seguintes é uma
    simulação curta assumindo que o player segue a recomendação.
  - *Recuperação*: nunca "volte e aperte o que pulou"; sempre recalcula a
    partir do estado real. Desvio só muda a cor da fila brevemente, sem alarme
    persistente.
  - *Fases*: sem dano no alvo / fora de combate por X s → pausa. Volta a dar
    dano após pausa ou alvo novo → reinicia abertura (se `phaseRules` pedir).
- **UI (ImGui)**: faixa horizontal de ícones (próxima maior, depois 3–4
  menores) com rótulo da tecla, posição e escala arrastáveis, opacidade,
  esconder fora de combate. Janela de opções: escolher rotação, importar código,
  atualizar do repo, mapear rótulos de tecla por slot (arma 1–5, cura,
  utilidade 1–3, elite, F1–F5), ligar/desligar sons.
- **Rotações**: pasta local `addons/RotationCoach/rotations/`; atualização
  manual (botão) baixando `index.json` e arquivos do repo via HTTPS (raw do
  GitHub). Ícones via render API do GW2, cacheados localmente.

### 5.3 Editor web (`web/`, GitHub Pages)

- **Escolher profissão / elite spec** → carrega skills pela API do GW2.
- **Montar a abertura**: paleta de skills (ícones), arrastar para a sequência,
  reordenar, notas.
- **Montar a prioridade**: lista de regras ordenável; cada regra com condições
  do conjunto suportado pelo schema.
- **Importar de log**: colar link do dps.report → baixa o JSON do Elite
  Insights → escolhe o jogador → gera rascunho: abertura = casts até o primeiro
  ciclo repetido / primeiros N segundos; prioridade = ranking por ordem e
  frequência de uso fora da abertura; recharge efetivo estimado pelo menor
  intervalo entre casts. Tudo editável depois.
- **Pré-visualização**: simulação passo a passo da fila como o addon mostraria.
- **Exportar**: copiar código `GW2RC1:` e baixar `.json`. **Importar**: colar
  código ou abrir `.json` para editar.
- **Galeria**: navega as rotações do repo comunitário (lê `index.json`) e abre
  qualquer uma no editor. Link "Enviar para a comunidade" explica como abrir PR.
- Validação contra o mesmo `rotation.schema.json` usado pelo addon e pelo CI.

### 5.4 Repositório comunitário (`rotations/`)

- `rotations/<profissão>/<elite-spec>/<nome>.json`.
- GitHub Action: valida todos os arquivos contra o schema e regenera
  `rotations/index.json` (lista com meta + caminho) a cada merge.
- Contribuição por pull request; README explica o fluxo.

## 6. Decisões de "como" (minhas, corrigíveis)

- Addon em **C++20 + CMake**, ImGui do Nexus, `nlohmann/json`, deflate com
  `miniz` (ou equivalente leve).
- Editor em **Vite + TypeScript + React**, publicado por GitHub Action no
  GitHub Pages; deflate com `CompressionStream` nativo (fallback `pako`).
- Um repositório só (monorepo) para manter schema, addon, editor e rotações em
  sincronia.
- Distribuição do addon: GitHub Releases e, quando estável, listagem na
  biblioteca de addons do Raidcore.
- Nome provisório **GW2 Rotation Coach**; licença **MIT**.
- Idioma: interface em **inglês** por padrão (comunidade global) com tradução
  **PT-BR** desde o início, nos dois (addon e editor).
- "Alvo" para detectar downtime = último inimigo que recebeu dano do player.
- Sem rotação compatível com a spec atual → a faixa some; opções avisam.
- **MVP**: pipeline completo (schema → editor com import de log → código → addon
  com fila e recuperação) com **uma** build de benchmark pouco dependente de
  recurso; depois expandir builds.

## 7. A verificar no início da implementação

- Nomes e formato exatos dos eventos ArcDPS repassados pelo Nexus e se cobrem
  ativação/cancelamento, troca de arma e buffs do player local.
- Se `dps.report/getJson` permite CORS a partir do GitHub Pages; se não, o
  editor aceita upload do arquivo JSON do Elite Insights como alternativa.
- Efeito atual da alacrity no recharge em PvE (valor muda com balanceamento —
  deixar configurável).
- Detecção de "nova fase" confiável só com eventos do player (invulnerabilidade
  do alvo, troca de alvo, ausência de dano).

## 8. Deixado para o construtor

- Tamanhos de janela de tolerância (pulo na abertura, N desvios, segundos de
  pausa) — começar com valores razoáveis e expor nas opções.
- Visual exato da faixa de ícones e do editor, desde que siga o descrito.
- Heurística fina do conversor de log.
- Estrutura interna de código de cada parte.
