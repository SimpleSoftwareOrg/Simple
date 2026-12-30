# pageaddress: patterns of page addresses, reading and writing them

Pure: no clock, no files, no state, no allocation. The table of rows is the caller's; this module holds none.

## Contract

| Function | Result |
|---|---|
| `pageaddress_read(rows, count, text, &address)` | true and `address` set when `text` is an address of one row; false leaves `address` as it was |
| `pageaddress_write(rows, count, &address, &text)` | appends the address; true only when reading it back gives the same row and values, else nothing is added |
| `pageaddress_sound(rows, count, &bad_row)` | `PAGEADDRESS_SOUND`, or the first fault in table order and the row that has it (for parents: the row whose parent is missing, or the first row of the circle); a test of the table calls it |

A row is `{name, pattern, parent, title, thing, area, takes, reserved, says}`. `parent` is the name of another row or NULL. `thing`, `area` and `says`
(one optional quiet line for the page list; may be NULL) are the caller's and are not read here. `takes` has bit `1 << name` for each name that may stand behind `?`.
Values are slices of the text given to `pageaddress_read`.

## Pattern

`/`, or `/word` repeated. A word is `[a-z0-9_-]+` or a placeholder, at most 2 placeholders:

| Placeholder | Value |
|---|---|
| `{night}`, `{month}` | a real day `YYYY-MM-DD`; `YYYY-MM`; 2020 to 2099 |
| `{number}` | 1 to 4294967295, no leading zero |
| `{id}` | a UUID in small letters |
| `{name}` | `[a-z][a-z0-9_]{0,23}` without `__` |
| `{own}` | `[a-z0-9_]{1,21}` |
| `{till}` | 1 to 10 digits, or `new-` and 1 to 10 digits |
| `{eik}` | 9 or 13 digits |
| `{place}` | 0 to 9999, no leading zero |
| `{form}` | 32 of `0-9a-f` |
| `{field}` | `{name}`, or `{name}.{number}` |
| `{line}` | `{number}`, `{number}.{number}` or `{number}.{number}.{number}`: a text, a text from one of its lines on, and the version in which the reading began |

When two rows match, the one with a fixed word where the other has a placeholder wins (the first such place decides).

## Behind `?`

At most 2 `name=value`, parted by `,`, each name once, and only names the row takes: `after` (`<key>.<row id>`, key as `{name}`, row
id `[A-Za-z0-9._-]{1,64}`), `from` (a path of the table without `?`), `pick` (as `{name}`), `try` (`[A-Za-z0-9._]`, as long as the address has room: a number, or
`{number}.before` for the same page as it stands without the try; what is neither is read too, so that the page can say that there is no such try), `part` (as `{number}`), `on` (a row id), `night`, `month` (as the placeholders), `span` (`week`, `month`,
`last_month`). A `#` is never part of an address.

## Limits and faults

- A whole address, the part behind `?` included, has at most 128 bytes: it fits one buffer. A longer one is not read and not written.
- A table has 1 to 128 rows (`PAGEADDRESS_BAD_ROW` otherwise, and for a row without name, pattern, title or thing, a name twice, or an
  unknown bit in `takes`).
- `PAGEADDRESS_BAD_PATTERN`: a pattern of another form.
- `PAGEADDRESS_RESERVED`: `/ui/...`, `/cdn-cgi/...`, `/app/...`, `/pic/...`, exactly `/look`, `/press`, `/text`, `/receipt`,
  `/pic-ok`, and any pattern whose first word is a placeholder.
- `PAGEADDRESS_AMBIGUOUS`: two rows can match one text and neither wins (the same shape, or fixed words crossed).
- `PAGEADDRESS_NO_PARENT`, `PAGEADDRESS_TOO_LONG` (the longest path of the pattern is over 128 bytes),
  `PAGEADDRESS_CIRCLE` (the parents of a row come back to it).

## Files

`src/pageaddress_kinds.c` (placeholders), `_names.c` (names behind `?`), `_read.c`, `_write.c`, `_sound.c`. `tests/kit.c` holds a table
with every form, used by the tests and the fuzz target.
