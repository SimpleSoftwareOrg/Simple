# `screenparts`: the table of parts for `lib/view/screendoc`

    screenparts <basic catalog.json> <table catalog.json> <form catalog.json> <chart catalog.json> parts.json > lib/view/screendoc/kinds/src/screendoc_kinds.c

It reads the JSON Schemas of A2UI's basic catalog, JUI's table, form and chart catalogs, and `parts.json`: the parts, settings, choices and icons a
screen may use. Types and what is needed come from the schemas; `parts.json` can only choose less, or need more. A name the schemas do not
have, a part that stands in more than one catalog, a needed setting left out, or a type the check does not know stops the tool with one sentence and exit code 1.

Run it again when the pin of JUI changes. The present table is from

- JUI `8ae52da769e7`, `catalogs/table/catalog.json`
- A2UI `1dec625a065ee1054d797fc96984462e84e77a51` (JUI's `conformance/a2ui.version`), `catalogs/basic/v1/catalog.json`

A text that the schema describes as ISO 8601 is a day. A choice that the schema also takes from a function or from the data (`anyOf`) says so in the table.

`own` in `parts.json` describes what the renderer adds and no schema carries (JUI's `docs/catalogs/basic.md`): `juiTone`, `juiStrong`, `juiSize` and
`juiRows`, each written like a line of a schema. A name that a schema has as well stops the tool: then it goes out of `own`.

In `parts.json`, `"field"` takes the value of an input as the place of a field (`/form/name`), `"fault"` the sentence at a field, `"written"` a text that never
comes from the data, `"rows"`, `"point"`, `"amount"` and `"state"` the rows, the name and the number of a chart and whether that is whole; a list for a plain text of the schema allows only these texts. `true` takes a setting, a list takes these choices, a number is the highest number allowed.

`served` in `parts.json` names what a schema needs and the server writes itself, such as the `values` of a `Series`: a document does not have it.
