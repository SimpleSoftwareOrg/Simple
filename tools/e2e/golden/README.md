# tools/e2e/golden: what the old server declares

Written once by the old runner (`tools/parity/old`, T600b; deleted in phase 6, so these files are frozen) with `parity_old golden tools/e2e/golden`, from the old
app's registry as it stands (`plan/wave5/port.md` 6.1, ruling AJ1). Nothing here is edited by hand; a change of the
old registry is followed by a new run, and `old_golden_test` and `old_rows_test` fail until it is.

| File | Content | Target, symbol |
|---|---|---|
| `rows/<family>.txt` | one family of the old registry: its row, its actions and every tool of its toolset | `:rows_<family>`, `golden_rows_<family>` |
| `rows/server.txt` | the server row | `:rows_server`, `golden_rows_server` |

Catalog and Front table tasks compare their rows with the `rows/` files through these `c_embed`
targets (`<symbol>` and `<symbol>_len`).

The rows of today leave out `,"additionalProperties":false` at the end of a schema, because Front writes it for the family. `golden_schema_whole`
(`:schema`) puts it back before a test compares a schema with a row file.

## Row files

One field a line, `<key> <value>`, in the order below; a text value is escaped as a transcript escapes it
(`tools/e2e/case`: `\\`, `\n`, `\r`, `\t`, `\xHH` for other control bytes and DEL; every other byte as it is), so
each value is exactly one line; numbers are decimal.

```
family.order <index in the registry's families>
family.name, family.title, family.summary
then per action, in the family's order:
action.order <index>, action.family, action.name, action.summary, action.tool
toolset.order <index in the registry's toolsets>
toolset.name
then per tool, in the toolset's order (the index CLUB_CALLED stores):
tool.order <index>, tool.name, tool.title, tool.description, tool.schema, tool.flags <MCP_TOOL_* bits>
```

`server.txt`: `server.name`, `server.version`, `server.instructions`, `server.families`, `server.toolsets`.
