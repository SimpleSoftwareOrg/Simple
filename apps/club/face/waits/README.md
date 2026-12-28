# waits

Pure package that builds the "Waits for you" card on the "Tonight" page from one or more waiting sources.

Currently it has one source: unread required know-how articles (`knowhow.list` with `to_read = 1`). A second source (such as waiting posts) is one more entry in the `waits_card_source` list in `src/waits.c`.

## Table (`waits_table`)

- Outer shape: `WAITS_SHAPE_OUTER` (`id = "waits"`), omitted when nothing waits.
- List `rows` (`WAITS_SHAPE_ROW`): `id`, `text`, `to` (link with `.thing = "page_knowhow"`, value `"page_knowhow:all"`).

## Sentences

- 1 row, no rest: `1 article to read`
- 2 to 40 rows, no rest: `<count> articles to read`
- More rows than the read gave (more than 40 rows or `rest > 0`): `More than <count> articles to read`
- Nothing waiting (0 rows, no rest): no outer row emitted.

## Bounds and hostile input

- `waits_card_tally_source` inspects at most `WAITS_COUNT_MAX` (40) rows via `rows_data_next`, peeks at most one more row to detect overflow, and reads `rows_data_rest` once. It reads no cell bytes from any row.
- Work is strictly bounded by 41 row steps regardless of input buffer size.
- Text formatting uses a fixed 64-byte stack buffer (`WAITS_TEXT_BYTES`).
