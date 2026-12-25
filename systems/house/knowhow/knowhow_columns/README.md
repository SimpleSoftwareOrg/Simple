# knowhow_columns

Pure data-cell builders, `rows_table` definitions and text-formatting helpers for `knowhow.ask`. It depends only on
`lib/` packages (`core`, `rows`, `textfind`, `eutime`) and holds no state, no instance, no rights and no dependency on
`knowhow_keep`. Callers pass plain values in (`knowhow_columns_article`, `knowhow_columns_hit`) and decide visibility
and privacy before calling.

Shapes defined in `knowhow_columns.h`: `KNOWHOW_COLUMNS_SHAPE_ARTICLE` (2) and `KNOWHOW_COLUMNS_SHAPE_FOUND` (7) are in
use now; shapes 3 to 6 and 8 are reserved for future reads.

## List columns (`knowhow_columns_list_table`, shape 2)

| Column | Kind | Label | Rank | Class | Value |
|---|---|---|---|---|---|
| `id` | identity | Number | 3 | open | article number as text |
| `open` | link | Open | 1 | open | `article:<id>` |
| `title` | words | Article | 1 | open | title (masked), or `(text not available)` when `has_text` is 0 or title is empty |
| `tags` | words | Tags | 2 | open | tags joined with `, `, whole tags up to 240 bytes then ` ...`; omitted without tags or text |
| `access` | state | For | 2 | open | `owners only` when `owners_only` is set, else `staff` |
| `changed` | day | Changed | 2 | open | `changed_day` |
| `by` | words | By | 3 | staff | `editor_name` (masked), or `person <editor>` when `editor_name` is empty |
| `version` | number | Version | 3 | open | `version` |
| `check` | state | Checked | 2 | open | `not checked for 180 days` when `stale` is set, `checked` when `checked` is set, else omitted |
| `read` | state | Reading | 1 | open | `read` or `must read` when `asked` is set, else omitted |
| `for_whom` | words | Required for | 1 | open | flags joined with `, `: `everyone`, `you`, `the bar`, `the door`, `some positions`; omitted when none is set |

## Search columns (`knowhow_columns_found_table`, shape 7)

| Column | Kind | Label | Rank | Class | Value |
|---|---|---|---|---|---|
| `id` | identity | Number | 3 | open | article number as text |
| `open` | link | Open | 1 | open | `article:<id>` |
| `title` | words | Article | 1 | open | title (masked), or `(text not available)` when `has_text` is 0 or title is empty |
| `hits` | number | Found | 2 | open | `hits` |
| `snippet` | words | Text | 1 | open | slice from `knowhow_columns_span` with `...` at trimmed ends; omitted when no hit remains or `has_text` is 0 |

## Helpers

- `knowhow_columns_today(time_us)` — local day at `KNOWHOW_COLUMNS_UTC_OFFSET_S` (7200).
- `knowhow_columns_stale(checked_day, created_us, today)` — true when `today - since >= 180`, where `since` is `checked_day` or the creation day when 0.
- `knowhow_columns_boundary(text, place)` — backs up over UTF-8 continuation bytes (`0x80..0xBF`).
- `knowhow_columns_span(slice, needle, start, finish)` — first hit snippet bounds (40 bytes before, up to 120 bytes long, UTF-8 aligned); returns false without a hit. Shared by both text and data search replies.
- `knowhow_columns_put_day(builder, key, day)` and `knowhow_columns_put_time(builder, key, time_us)` — text-mode date and `YYYY-MM-DD HH:MM` formatting helpers moved from `knowhow.ask` (note: `put_time` emits a literal space and is for text replies).
- `knowhow_columns_tag_listed(tags, tag)` — matches a comma-separated tag ignoring ASCII case (`A` to `Z`). Bounded by `tags.len` (single linear pass, no backtracking).
- `knowhow_columns_text_holds(text, body)` — validates strict UTF-8 without control characters (allowing newline and tab when `body` is true). Bounded by `text.len`.
- `knowhow_columns_sort(order, count)` — iterative in-place heapsort over caller callbacks (`before`, `swap`) with no recursion or allocation; returns the number of comparisons. Bounded by at most `2 * count * log2(count)` comparisons (under 10,000 for 512 items).

## Files

- `knowhow_columns.h` — public types, shapes, helpers, row writers and tables.
- `src/knowhow_columns_internal.h` — column keys and internal declarations.
- `src/knowhow_columns_helpers.c` — day, staleness, UTF-8 cut, snippet span, `id`/`open`/`title`/`by` cells, day/time text helpers.
- `src/knowhow_columns_table.c` — `knowhow_columns_list_table` and `knowhow_columns_found_table`.
- `src/knowhow_columns_list.c` — `knowhow_columns_put_article`.
- `src/knowhow_columns_found.c` — `knowhow_columns_put_hit`.
- `src/knowhow_columns_order.c` — `knowhow_columns_tag_listed` and `knowhow_columns_sort`.
- `tests/knowhow_columns_test.c` — unit tests over plain structs (table metadata, every flag alone and off, missing title, 160-byte title with newline, 240/241-byte tags, stale edges, snippet positions and Cyrillic borders, needle absent, NULL inputs, day/time text, tag matching, heapsort order and 512-item comparison bound).
