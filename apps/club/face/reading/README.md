# reading

Pure package that shapes know-how row reads for the club pages:

- `reading_fill` / `reading_table`: wraps `knowhow.list` (`to_read = 1`) for the `must_read` block.

It holds no state, reads no clock, performs no I/O, allocates no memory, and makes no access decisions.

## `reading_table`

Outer shape: `READING` (shape 1, omitted when zero valid rows are present).

| Shape, list | Columns | Class |
|---|---|---|
| `READING`, outer | `id` (`"reading"`), `headline` (`"1 to read"`, `"3 to read"`, or `"More than 40 to read"` when `rest > 0` or rows exceed 40) | open |
| `ROW`, `rows` | `id`, `open` (`article`), `title`, `line_words` | open |

## Bounds

- `reading_fill` makes two linear passes over `unread`, bounded by `READING_ROWS_MAX` (40). Rows with an empty `id` are skipped.
