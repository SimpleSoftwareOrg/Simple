# waits

Pure package that builds the "Waits for you" card on the "Tonight" page from one or more waiting sources.

It has two sources: waiting posts (`posting.waiting_count`, marked `extra: true`) and unread required know-how articles (`knowhow.list` with `to_read = 1`). When both have rows, the posts row stands above the articles row.

## Table (`waits_table`)

- Outer shape: `WAITS_SHAPE_OUTER` (`id = "waits"`), omitted when nothing waits.
- List `posts` (`WAITS_SHAPE_POST`, 0 or 1 row): `id`, `text` (taken verbatim from the read), `to` (link with `.thing = "page_posts"`, value `"page_posts:all"`).
- List `rows` (`WAITS_SHAPE_ROW`, 0 or 1 row): `id`, `text`, `to` (link with `.thing = "page_knowhow"`, value `"page_knowhow:all"`).

## Sentences

- Posts row: `text` from `posting.waiting_count`, omitted when unread, missing, or empty.
- Articles row: `1 article to read`, `<count> articles to read` (2 to 40), or `More than <count> articles to read`.
- Nothing waiting (both lists empty): no outer row emitted.

## Bounds and hostile input

- `waits_card_text_row` reads at most one row via `rows_data_next` and reads its `text` column once.
- `waits_card_tally_source` inspects at most `WAITS_COUNT_MAX` (40) rows via `rows_data_next`, peeks at most one more row to detect overflow, and reads `rows_data_rest` once. It reads no cell bytes from any article row.
- Work is strictly bounded by 1 row step for posts and 41 row steps for articles regardless of input buffer size.
- Text formatting uses a fixed 64-byte stack buffer (`WAITS_TEXT_BYTES`).
