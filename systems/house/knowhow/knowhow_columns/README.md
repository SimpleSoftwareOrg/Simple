# knowhow_columns

Pure data-cell builders, `rows_table` definitions and text-formatting helpers for `knowhow.ask`. It depends only on
`lib/` packages (`core`, `rows`, `textfind`, `eutime`, `jutf8`) and `//systems/house/knowhow/knowhow_pieces`, and holds no
state, no instance, no rights and no dependency on `knowhow_keep`, the catalog or `house_roles`. Callers pass plain values
in (`knowhow_columns_article`, `knowhow_columns_hit`, `knowhow_columns_detail`, `knowhow_columns_link_item`) and decide
visibility and privacy before calling.

Shapes defined in `knowhow_columns.h`: `KNOWHOW_COLUMNS_SHAPE_LINE` (1), `KNOWHOW_COLUMNS_SHAPE_ARTICLE` (2),
`KNOWHOW_COLUMNS_SHAPE_PIECE` (3), `KNOWHOW_COLUMNS_SHAPE_HEADING` (4), `KNOWHOW_COLUMNS_SHAPE_BODY` (5),
`KNOWHOW_COLUMNS_SHAPE_LINK` (6) and `KNOWHOW_COLUMNS_SHAPE_FOUND` (7) are in use; shape 8 is reserved. Shapes 9 to 17 are the ones of a page.

## List columns (`knowhow_columns_list_table`, shape 2)

| Column | Kind | Label | Rank | Class | Value |
|---|---|---|---|---|---|
| `id` | identity | Number | 3 | open | article number as text |
| `open` | link | Open | 1 | open | `article:<id>` |
| `title` | words | Article | 1 | open | title (masked), or `(text not available)` when `has_text` is 0 or title is empty |
| `tags` | words | Tags | 2 | open | tags joined with `, `, whole tags up to 240 bytes then ` ...`; omitted without tags or text |
| `access` | state | For | 2 | open | key: `owners_only` when `owners_only` is set, else `staff` |
| `access_words` | words | For | 2 | open | `words_of` = `access`: `Owners only` or `Staff` |
| `changed` | day | Changed | 2 | open | `changed_day` |
| `by` | words | By | 3 | staff | `editor_name` (masked), or `person <editor>` when `editor_name` is empty |
| `version` | number | Version | 3 | open | `version` |
| `check` | state | Checked | 2 | open | key: `not_checked` when `stale` is set, `checked` when `checked` is set, else omitted |
| `check_words` | words | Checked | 2 | open | `words_of` = `check`: `Not checked for 180 days` or `Checked`; omitted when `check` is omitted |
| `read` | state | Reading | 1 | open | key: `read` or `must_read` when `asked` is set, else omitted |
| `read_words` | words | Reading | 1 | open | `words_of` = `read`: `Read` or `Must read`; omitted when `read` is omitted |
| `for_whom` | words | Required for | 1 | open | flags joined with `, `: `everyone`, `you`, `the bar`, `the door`, `some positions`; omitted when none is set |

## Search columns (`knowhow_columns_found_table`, shape 7)

| Column | Kind | Label | Rank | Class | Value |
|---|---|---|---|---|---|
| `id` | identity | Number | 3 | open | article number as text |
| `open` | link | Open | 1 | open | `article:<id>` |
| `title` | words | Article | 1 | open | title (masked), or `(text not available)` when `has_text` is 0 or title is empty |
| `hits` | number | Found | 2 | open | `hits` |
| `snippet` | words | Text | 1 | open | slice from `knowhow_columns_span` with `...` at trimmed ends; omitted when no hit remains or `has_text` is 0 |

## Get columns (`knowhow_columns_get_table`, shape 2 with lists `text`, `heading`, `body`, `links`)

Outer row (shape 2) repeats all 14 columns of `knowhow_columns_list_table` with identical definitions (shared writer
`knowhow_columns_put_article_cells`), plus:

| Column | Kind | Label | Rank | Class | Value |
|---|---|---|---|---|---|
| `state` | state | State | 1 | open | key: `archived` when archived, else omitted |
| `state_words` | words | State | 1 | open | `words_of` = `state`: `Archived`; omitted when `state` is omitted |
| `checked_on` | day | Checked on | 2 | open | day of last check; omitted when never checked |
| `checked_version` | number | Checked at version | 3 | open | version of last check; omitted when never checked |
| `checked_by` | words | Checked by | 3 | staff | checker name or `person N`; omitted when never checked |
| `readers` | words | Marked read by | 3 | staff | names joined by `, ` (at most 400 bytes, whole names, then ` ...`), built with `knowhow_columns_add_reader` |
| `may_change` | switch | May change | 3 | open | 1 when caller may update, else 0 |
| `pieces` | number | Pieces | 3 | open | total piece count from `knowhow_pieces` |
| `next` | number | Next piece | 3 | open | first piece not in this answer; omitted at the end |

Inner lists: `text` (shape 3, parent 2: `id`), containing `heading` (shape 4, parent 3: `id`, `words` label `Heading`)
and `body` (shape 5, parent 3: `id`, `words` label `Text`), and `links` (shape 6, parent 2: `id`, `open`, `title`,
`state`, `state_words` with `words_of` = `state`). Each non-empty piece carries at most 40 pieces and 2,400 bytes (`KNOWHOW_COLUMNS_LOOK_BYTES`) of words (marks
counted); the first piece always goes in. `knowhow_columns_put_detail` makes two linear passes over `knowhow_pieces`
(one to count and find `next`, bounded by `KNOWHOW_PIECES_MAX` = 4,096; one to emit up to `next`, calling
`knowhow_pieces_plain` at most 41 times to plan and 40 times to emit).

## Page columns (`knowhow_keep_page_table`, shape 9 with lists `notes`, `text`, `asked`, `mine`, `ways`, `also`, `links`)

For the pages of the club, in lists and for one article. It holds no name of a person: `id`, `open`, `title`, `tags`, `changed`,
`version`, and `end_words` (class `open`: in lists, `Must read` when `!to_read` and unread and `Owners only`, joined with `, `; tags are left out; max 85 bytes). This package writes the cells; `knowhow_keep` fills the rows and owns the table, because the club may use modules only.

- `notes`: `Archived`, `Owners only`, `Required for the bar` (the words of `for_whom`), `Must read`. On the page of the article the last one also says how to confirm the reading, with the title and
  the version: Claude finds the number `mark_knowhow_read` takes with `search_knowhow`, and an old version is refused. The number stands there instead when the page would not
  show the title exactly as it was written: only Latin and Cyrillic letters and the signs of a keyboard, no quotation mark, no double blank.
  An archived article asks for nothing. A list of only what must be read leaves `Must read` out: its heading says it.
- `text`: one row for each line that is written, because a page turns a line break inside a cell into a space. Marks are taken off
  as in the pieces of the tool. Only a single line above 800 bytes is cut, at a sentence or a word.
- One look shows up to 40 lines or 6,000 bytes, so that it fits into the 16,384 bytes a page keeps for a block.
- `asked`: `words`, one line above the button, emitted with it: `You have read this version.`, `You are asked to read this.` (required, unread, not archived) or `You have not marked this as read.`
- When the article is no longer in the version `begun` names, `notes` says that it has changed and is to be read again, and the last page has, in place of the button,
  `To mark it as read, start again from the beginning.` in `asked`. An address without a version (`105.41`) has only the second line. "Read on" keeps the old version, so no later page takes a yes.
- `mine`: `id` (`<article>.<version>`), `words` (`I have read this`, once it is read `Done`), `waits` (switch: false once it is read), `tap` (`knowhow.read`), `thing` (`<article>`), `seen` (`<version>`), emitted on the last page when `may_press` is set and the reading began with the latest version (or it is read already). With `may_press` no page has the `tell Claude` note, and the pages before the last say nothing about the button. The row stays after the press, so nothing on the page moves.
- `ways`: `id`, `open`, `title`: "Read on" (`105.41.2`: line 41, begun in version 2) while there is more, "From the beginning" (`105`) when the look did not begin there.
- `also`: the words `See also`, once, only when a link follows.
- `links`: `id`, `open`, `title` of the articles to see also.

## Helpers

- `knowhow_columns_today(time_us)` — local day at `KNOWHOW_COLUMNS_UTC_OFFSET_S` (7200).
- `knowhow_columns_stale(checked_day, created_us, today)` — true when `today - since >= 180`, where `since` is `checked_day` or the creation day when 0.
- `knowhow_columns_boundary(text, place)` — backs up over UTF-8 continuation bytes (`0x80..0xBF`).
- `knowhow_columns_letter_start(body, offset)` — advances over UTF-8 continuation bytes (`0x80..0xBF`).
- `knowhow_columns_span(slice, needle, start, finish)` — first hit snippet bounds (40 bytes before, up to 120 bytes long, UTF-8 aligned); returns false without a hit. Shared by both text and data search replies.
- `knowhow_columns_find_piece(steps, body, target, info)` — counts pieces in a single `knowhow_pieces` pass and captures `target` if found.
- `knowhow_columns_add_reader(buffer, name, person)` — appends one reader (or `person N`) within `KNOWHOW_COLUMNS_READERS_SHOWN` (400 bytes).
- `knowhow_columns_put_day(builder, key, day)` and `knowhow_columns_put_time(builder, key, time_us)` — text-mode date and `YYYY-MM-DD HH:MM` formatting helpers moved from `knowhow.ask`.
- Pure text writers moved from `knowhow.ask` (`src/knowhow_columns_text.c`, `src/knowhow_columns_lines.c`): `put_name`, `put_head_line`, `put_tags_line`, `put_steps`, `put_steps_from`, `put_body_page`, `put_checked`, `put_own_read`, `put_snippet_line`, `put_search_head`, `put_positions`, `put_roles`, `put_list_line`, `put_list_more`, `put_version_line_item`, `put_link_line`, `put_restored_line`.
- `knowhow_columns_tag_listed(tags, tag)` — matches a comma-separated tag ignoring ASCII case (`A` to `Z`). Bounded by `tags.len` (single linear pass, no backtracking).
- `knowhow_columns_text_holds(text, body)` — validates strict UTF-8 without control characters (allowing newline and tab when `body` is true). Bounded by `text.len`.
- `knowhow_columns_sort(order, count)` — iterative in-place heapsort over caller callbacks (`before`, `swap`) with no recursion or allocation; returns the number of comparisons. Bounded by at most `2 * count * log2(count)` comparisons (under 10,000 for 512 items).

## Files

- `knowhow_columns.h` — public types, shapes, helpers, row writers and tables.
- `src/knowhow_columns_internal.h` — column keys and internal declarations.
- `src/knowhow_columns_helpers.c` — day, staleness, UTF-8 cut, snippet span, `id`/`open`/`title`/`by` cells, day/time text helpers.
- `src/knowhow_columns_table.c` — `knowhow_columns_list_table`, `knowhow_columns_found_table` and `knowhow_columns_get_table`.
- `src/knowhow_columns_list.c` — `knowhow_columns_put_article_cells` and `knowhow_columns_put_article`.
- `src/knowhow_columns_found.c` — `knowhow_columns_put_hit`.
- `src/knowhow_columns_get.c` — `knowhow_columns_find_piece`, `knowhow_columns_add_reader`, `knowhow_columns_put_detail`, `knowhow_columns_put_link_row`.
- `src/knowhow_columns_text.c` — moved article/search text writers and `knowhow_columns_put_steps_from`.
- `src/knowhow_columns_lines.c` — moved list/history/link/requirement/restore text writers.
- `src/knowhow_columns_order.c` — `knowhow_columns_tag_listed` and `knowhow_columns_sort`.
- `tests/knowhow_columns_test.c`, `tests/knowhow_columns_text_test.c`, `tests/knowhow_columns_get_test.c` — unit tests over plain structs.
