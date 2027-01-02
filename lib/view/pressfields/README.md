# pressfields

What an action asks for, read from the one description it already has: the JSON Schema of its tool.
A hint adds only what the schema cannot say (an amount of money, a day, the read a choice comes from, a field the server fills, a row list and its cells).

`pressfields_describe` gives the fields: name, kind, limits, whether required, choices, and for `PRESSFIELDS_ROWS` the `id` cell and up to 12 editable cells.
`pressfields_read` takes what a page sent and writes the arguments of the tool, in the order of the schema:

- a string is what a person typed and is read as such; a number in a field for money is whole cents; a list of one is taken only for `PRESSFIELDS_CHOICE` (a `Select`); `null`, `""` and an empty list are "not given"; inside rows, a JSON number is refused for non-numeric kinds (`WORDS`, `LONG`, `CHOICE`, `DAY`, `MONTH`, `CLOCK`);
- `PRESSFIELDS_FAULTS`: one non-empty sentence for each field (or row and cell, up to 64 stored with overflow counted in `more`) that is missing or outside its limits; when a row value or `id` does not fit in its buffer, the fault names the row by its 1-based place (`"row 3"`). Arguments are emptied on every non-`PRESSFIELDS_READ` answer;
- `PRESSFIELDS_STRANGE`: a field or row cell the action does not have, or one that only the server fills. Nothing is read then (output is emptied).

An action with a required field of a kind that no form has (a plain list without `PRESSFIELDS_ROWS`, an object) is not described and cannot be opened for pages.

## Rows (`PRESSFIELDS_ROWS`)

A hint with `kind = PRESSFIELDS_ROWS` marks a JSON Schema `array` of `object` items as editable rows; hints with `cell` set configure individual cells of that array.
Limits: `maxItems` in `1..64` (default `PRESSFIELDS_ROWS_MAX = 64`), at most `PRESSFIELDS_CELLS_MAX = 12` non-`id` cells per row (and `PRESSFIELDS_IGNORED_MAX = 24` ignored display columns), required `id` cell (words or number), no nested `PRESSFIELDS_ROWS`, and no server-filled cells.

- Unknown cell names in any row return `PRESSFIELDS_STRANGE`; nothing is ignored silently.
- Missing, invalid, or duplicate row `id`s and cell violations are reported in `pressfields_faults` with `has_row`, `row`, and `cell`.
- `minItems` is enforced when the list is given, including optional row fields; an omitted or `null` optional list stays omitted.
- Optional `given->sent` holds baseline rows as the server sent them, matched by canonical `id`. A row whose `id` was not in `given->sent` is a fault of that row (`"This row is not on the page any more."`). Empty values and cells matching what the server sent are treated as "not given" and omitted; rows with no changed cells are omitted unless the list hint sets `PRESSFIELDS_HINT_KEEP_ROW`.

## Browser 16 KB payload limit

The browser action payload is capped at 16,384 bytes (`PRESSFIELDS_PAYLOAD_MAX`). Reserving 256 bytes for the envelope leaves 16,128 bytes for all lists and other context of one button:
- `CheckBox`: 5 B (`false`); `MoneyInput` / numeric `TextField`: 17 B (`-9007199254740991`); `Select`: longest escaped state + 2 B; `TextField` words: `6 * field_bytes + 2` (up to `\u00xx` per byte); display-only non-`whole` words: 130 B, because the page sends them too; `whole` column: 8,194 B; `id` (or identity): 66 B.
- With `field_bytes = 400`, a single editable word cell fits up to 6 rows (15,166 B); 7 rows (17,651 B) are refused by `screendoc` and `pageblocks_bind`.

Tests: `pressfields_test`, `pressfields_rows_test` (including the 160-byte fuzz crash input and 64 rows by 12 cells), `pressfields_fuzz`, and `pressfields_rows_fuzz` (seeded from `tests/seeds/pressfields_rows_fuzz/`).
