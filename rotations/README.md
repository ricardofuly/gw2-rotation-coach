# Community rotations

Each rotation is one JSON file at `rotations/<profession>/<elite-spec>/<name>.json`, following
[`schema/rotation.schema.json`](../schema/rotation.schema.json). Use lowercase folder names
(`elementalist/weaver/`); core specs use `core/` as the spec folder.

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
