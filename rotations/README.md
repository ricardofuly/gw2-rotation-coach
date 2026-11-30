# Community rotations

Each rotation is one JSON file at `rotations/<profession>/<elite-spec>/<name>.json`, following
[`schema/rotation.schema.json`](../schema/rotation.schema.json). Use lowercase folder names
(`elementalist/weaver/`); core specs use `core/` as the spec folder.

## Benchmark drafts

Most files here start as **benchmark drafts**: `npm --prefix web run benchmarks` reads `sources.json` (public golem
benchmark logs published by [Snow Crows](https://snowcrows.com/benchmarks)) and generates a draft per build with the
same importer the editor uses. Drafts have the opener and a priority guess, but no conditions (shroud, attunements,
weapon sets) and no build code. Existing files are never overwritten, so reviewed rotations are safe; `--force`
regenerates everything. Credit for the benchmarks goes to Snow Crows; the logs are linked in each file's `meta.source`.

Improving a draft (conditions, notes, `meta.buildCode` with the build template chat code `[&D...]`) and changing
`meta.author` to your name is the most useful contribution.

## Contributing (EN)

1. Build or adjust the rotation in the web editor (you can start from a dps.report benchmark log).
2. Download the `.json` from the editor's Export panel.
3. Open a pull request adding the file in the right folder. Put the benchmark log or guide in `meta.source`.
4. CI validates the file; `index.json` is regenerated automatically after merge — don't edit it by hand.

## Como contribuir (PT-BR)

1. Monte ou ajuste a rotação no editor web (dá para começar de um log de benchmark do dps.report).
2. Baixe o `.json` no painel Exportar do editor.
3. Abra um pull request adicionando o arquivo na pasta certa. Coloque o log ou guia de referência em `meta.source`.
4. O CI valida o arquivo; o `index.json` é regenerado automaticamente depois do merge — não edite à mão.
