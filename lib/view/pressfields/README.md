# pressfields

What an action asks for, read from the one description it already has: the JSON Schema of its tool.
A hint adds only what the schema cannot say (an amount of money, a day, the read a choice comes from, a field the server fills, a row list and its cells).

`pressfields_describe` gives the fields: name, kind, limits, whether required, choices, and for `PRESSFIELDS_ROWS` the `id` cell and up to 12 editable cells.
`pressfields_read` takes what a page sent and writes the arguments of the tool, in the order of the schema:

- a string is what a person typed and is read as such; a number in a field for money is whole cents; a list of one is a choice; `null`, `""` and an empty list are "not given";
- `PRESSFIELDS_FAULTS`: one sentence for each field (or row and cell, up to 64 stored with overflow counted in `more`) that is missing or outside its limits;
- `PRESSFIELDS_STRANGE`: a field or row cell the action does not have, or one that only the server fills. Nothing is read then (output is emptied).

An action with a required field of a kind that no form has (a plain list without `PRESSFIELDS_ROWS`, an object) is not described and cannot be opened for pages.

## Rows (`PRESSFIELDS_ROWS`)

A hint with `kind = PRESSFIELDS_ROWS` marks a JSON Schema `array` of `object` items as editable rows; hints with `cell` set configure individual cells of that array.
Limits: `maxItems` in `1..64` (default `PRESSFIELDS_ROWS_MAX = 64`), at most `PRESSFIELDS_CELLS_MAX = 12` non-`id` cells per row, required `id` cell (words or number), no nested `PRESSFIELDS_ROWS`, and no server-filled cells.

- Unknown cell names in any row return `PRESSFIELDS_STRANGE`; nothing is ignored silently.
- Missing, invalid, or duplicate row `id`s and cell violations are reported in `pressfields_faults` with `has_row`, `row`, and `cell`.
- Optional `given->sent` holds baseline rows as the server sent them, matched by canonical `id`. Empty values and cells matching what the server sent are treated as "not given" and omitted; rows with no changed cells are omitted.

## Browser 16 KB payload limit

The browser action payload is capped at 16,384 bytes (`PRESSFIELDS_PAYLOAD_MAX`). Reserving 256 bytes for the envelope leaves 16,128 bytes for the row array (`rows * (3 + sum(name_len + 4 + value_bytes)) <= 16128`):
- `CheckBox`: 5 B (`false`); `MoneyInput` / numeric `TextField`: 17 B (`-9007199254740991`); `Select`: longest state + 2 B; `TextField` words: `2 * field_bytes + 2` (JSON escaping); display words: 130 B; `whole` column: 8,194 B; `id` (or identity): 66 B (worst case) or ~14 B with short numeric id.
- With 64 rows: 12 `CheckBox` cells fit (9,792 B with short ids; 13,504 B with 64 B ids). 12 `MoneyInput` cells fit up to 55 rows with short ids and 2-byte keys, or 40 rows with 64 B ids and 6-byte keys (16,216 B). 6 `MoneyInput` cells fit at 64 rows with 64 B ids and 6-byte keys (15,424 B).
- With 40 rows (`SCREENDOC_ROWS_MAX`, the default when `rows` is omitted on a source): 9 `Select` cells (24 B states, 6-byte keys, 64 B ids) fit (16,216 B), and 6 `TextField` cells of `field_bytes = 20` fit (15,736 B). A single `field_bytes = 400` word cell fits up to 18 rows (16,186 B); 20 rows are refused by `screendoc` and `pageblocks_bind`.

Tests: `pressfields_test`, `pressfields_rows_test` (including 64 rows by 12 cells), `pressfields_fuzz`, and `pressfields_rows_fuzz`.
