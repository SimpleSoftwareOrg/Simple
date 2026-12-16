# outside.d1 row helper

`d1_row` reads the columns of one row of a D1 answer: an event, a series, a reservation or a missing id. It knows the
column names, turns each JSON value into its place in `d1_row` and remembers per column whether it was seen, good or
bad. It holds no state, no fold and no module rule: a helper of the `d1` subsystem, used by `d1.parse`, which keeps the
walk through the answer, the verdict on a whole row and the records it emits.

| Function | Meaning |
|---|---|
| `d1_row_key` | the column of a key, or `D1_ROW_COL_NONE` when the query did not ask for it; a key seen twice makes its column bad |
| `d1_row_value` | reads a value into its column; an object or a list is never a value |
| `d1_row_ok` | a column was read and is not bad |
| `d1_row_whole` | every column asked for was seen and every needed one is good |
| `d1_row_text` | one of the five texts of a reservation |
| `d1_row_brand_usable` | a brand has a number from 1 to 8 and lengths within its record |

`d1_row_scope` is what a value depends on besides itself: the family of the row (an event has other states than a
reservation, and may have a zero id) and the brands whose outside ids the columns `brand` and `extra` name.

The sizes of a reservation's texts, its table and language and its two states are stated here, because a helper may not
include the catalog of another system; `d1_parse` asserts that they equal those of the `reservations` catalog.

| File | Content |
|---|---|
| `d1_row.h` | the columns, the families, the row and the functions |
| `src/d1_row_value.c` | the column names and one reader per column |
| `src/d1_row_text.c` | the five texts, the name and its slug |
| `src/d1_row_brand.c` | which brand an outside id is |
| `tests/d1_row_test.c` | the named cases, per column and for every byte of a language |
