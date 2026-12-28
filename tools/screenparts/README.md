# `screenparts`: the table of parts for `lib/view/screendoc`

    screenparts <basic catalog.json> <table catalog.json> <work catalog.json> parts.json > lib/view/screendoc/table/src/screendoc_parts_table.c

It reads the JSON Schemas of A2UI's basic catalog and of JUI's table and work catalogs, and `parts.json`: the parts, settings, choices and icons a
screen may use. Types and what is needed come from the schemas; `parts.json` can only choose less, or need more. A name the schemas do not
have, a needed setting left out, or a type the check does not know stops the tool with one sentence and exit code 1.

Run it again when the pin of JUI changes. The present table is from

- JUI `2967dddb5815`, `catalogs/table/catalog.json`
- A2UI `1dec625a065ee1054d797fc96984462e84e77a51` (JUI's `conformance/a2ui.version`), `catalogs/basic/v1/catalog.json`
- JUI `7a7b0b480807`, `catalogs/work/catalog.json` (only `PaceBar` comes from it)

An empty `label` ("only a thin bar, not spoken") is described in the work catalog only since `7a7b0b480807`; a page that loads an older
renderer must not use it.

`own` in `parts.json` describes what the renderer adds and no schema carries (JUI's `docs/catalogs/basic.md`): `juiTone`, `juiStrong` and
`juiRows`, each written like a line of a schema. A name that a schema has as well stops the tool: then it goes out of `own`.

In `parts.json`, `true` takes a setting, a list takes these choices, a number is the highest number allowed. `"written"` takes a text that only the
screen writes (the schema's type must be a text), `"share"` a share from the data (the schema's type must be a number that may come from the data).
A list of choices may stand in the catalog's `$defs` behind `anyOf`, as `Tone` does.
