# facelist: a list of rows on a page, and its sentences

## A general list (`face_list.h`, target `list`)

Builds an A2UI v1.0 list document directly from a told `rows_table`, in phone form (below 600 px) and wide form (from 600 px). Pure: no clock, no files,
no state of its own. All JSON is written through `lib/fmt/jw`; optional `arguments` are streamed from `lib/fmt/jpull`.

### Plan

| Kind | Shown | Least width (px) | Weight |
|---|---|---|---|
| `WORDS` | yes | 160 | 9 |
| `MOMENT` | yes | 144 | 8 |
| `STATE` | yes | 120 | 7 |
| `DAY`, `MONEY` | yes | 96 | 5 |
| `NUMBER` | yes | 64 | 4 |
| `CLOCK` | yes | 56 | 3 |
| `IDENTITY`, `LINK`, `SWITCH`, `PICTURE` | never | - | - |

Wide rooms round down to a step before planning: `600`, `768`, `960`, `1200` (above `1200` stays `1200`). Below `600` is the phone form, which does not
depend on `room`. The renderer divides a row among its children with whole-pixel floor division:

```
inner = width of row (room - 24 - 16 for head; 32 less inside a borderless button when opens is set)
gaps  = 8 * (children - 1)
room  = inner - gaps
W     = sum of child weights (plus arrow weight 2 when opens is set)
child = room * weight / W
```

When `opens` is set in wide form, `row_go` (`Icon` `arrowForward`, weight 2) is the last child of `row_r` and `h_go` (`Text` `"Open"`, caption, weight 2)
is the last child of `head`. There is no `row_in` in wide form. Phone form stays unchanged.

| Rule | Phone (`room < 600`) | Wide (`room >= 600`) |
|---|---|---|
| Ranks | rank 1 only | ranks 1 and 2, table order |
| Excluded | kinds above, rank 3, classes in `classes_left_out` (same bits as `rows_bound`) | same |
| Capacity | top line: first 2 non-state; below: up to 2 lines, state first then others | at most 6 columns (`FACE_LIST_COLUMNS_MAX`) |
| Dropping | overflow counted in `dropped` | while count > 6 or any kept column gets less than its least width by the rule above, drop last rank 2, then last rank 1; first stays |
| Widths | `pixels` is 0 | exact renderer share for the stepped room, with or without `opens` |

### Limits

- `room` from 200; `rows` from 1 to 40; `name` accepted by `screendoc_name_sound` (max 32); non-empty `read` and `title`.
- `table` must pass `rows_table_sound` and `rows_table_told`. `opens`, when set, needs a `LINK` column and an `id` column on the outer row.
- Output writes at most 25 parts (`FACE_LIST_PARTS_MAX`); on `FACE_LIST_TOO_LONG` or write failure, `out` is truncated back to its starting length.
- A document keeps at most 3,000 bytes of the renderer's room (`FACE_LIST_KEPT_MAX`, counted by `screenweight`): 1,738 with two columns (`notices`) that open something, 2,898 with six (`catalog`).
- 40 rows of six columns are more parts than one screen draws, and 40 rows of long words more than it stores: the page that shows the list makes it shorter
  and says how many more there are (`lib/view/blockpage`). A caller without that must ask for fewer rows.
- `answers` is no name for a list: the page keeps it for itself.

### What it does not do

- Tone of a state (cells are plain verbatim text).
- Headings of groups.
- Lists inside a row (outer shape columns only).
- Search bounds: column planning scans the column table once (plus at most 5 drops over at most 6 kept columns); text cleaning and validation scan each input once (with a fixed 13-entry quote table and O(1) emoji neighbor checks in `jutf8`).

## The sentences around a list (`face_list_words.h`, target `list_words`)

Writes the three sentences that stand around a general list: how many rows remain, what stands when the list is empty, and how to ask for a change
while no button exists. Pure: no clock, no files, no state of its own.

| Function | Takes | Writes / returns |
|---|---|---|
| `face_list_more` | `rest`, `out` | nothing for `0` (returns `true`); else `<number> more` using `face_words_number`, up to `UINT64_MAX` |
| `face_list_empty` | `words`, `plural`, `out` | `words` when non-empty, else `No <plural> yet.`; returns `false` when both are empty |
| `face_list_foot_write` | `foot`, `out` | `ask` with `{thing}` replaced by the cleaned `thing`, or `without` when nothing readable remains; `ask` unchanged when it has no mark |
| `face_list_foot_sound` | `foot` | checks `ask` (and `without` when needed) for length, printable single-line UTF-8, ending, quote pair, marks and ellipses |

| Limit | Value | Rule |
|---|---|---|
| `FACE_LIST_FOOT_BYTES` | `512` | buffer size for a foot sentence including the zero byte (`360 - 14 + 160 + 1 = 507 <= 512`) |
| `FACE_LIST_THING_BYTES` | `80` | cleaned `thing` limit; longer values are never cut and give `without` instead (trailing blanks and hidden signs outside emoji do not count) |
| `FACE_LIST_MORE_BYTES` | `64` | nominal buffer size for a `more` sentence |
| `ask` / `without` length | `1..360` bytes | printable UTF-8 on one line, no hidden signs, ends with `.` or `."`, one non-empty straight-quote pair, no `...` or `…`, no stray `{` or `}` |
| `{thing}` marks in `ask` | `0..2` | `without` may be empty only when `ask` has `0` marks; `without` holds no mark |

Outside `thing` text is sanitized before substitution: line breaks and control bytes become a single space, hidden signs are dropped except inside
an emoji (`json_utf8_in_emoji`), straight and curly double quotes become `'`, `{`, `}` and `…` are dropped, outer blanks are removed, repeated blanks
collapse to one, and broken UTF-8 becomes `?`. If an answer does not fit in `out`, `out` is truncated back to its prior length and the call returns `false`.

## One thing (`face_detail.h`, target `detail`)

Writes the A2UI v1.0 detail document for one thing (one row with `"rows":1` and optional named lists inside it) directly from a told `rows_table`.
Pure: no clock, no files, no state of its own, and no `room` in the ask, so the same bytes stand at every width.

- **Headline and list titles.** `screendoc` allows only `body` and `caption` for `Text.variant` (no heading variant exists); both leave `variant` out because the renderer defaults to `body`.
- **Facts.** Shown kinds of the thing's shape (`WORDS`, `NUMBER`, `MONEY`, `DAY`, `MOMENT`, `CLOCK`, `STATE`), rank 1 then rank 2 then rank 3,
  table order within each rank, at most 12 (`FACE_DETAIL_FACTS_MAX`); overflow is counted in `dropped`. Identities, links, switches and pictures
  are never shown. Each fact is a `Row` with a literal `caption` label (weight 1) and a `juiVerbatim` value bound to the column (weight 2).
- **Left out classes.** Same bits as `face_list_ask`. A left out fact keeps its label and place with literal value `not shown`, and its column
  name stands nowhere in the document. A left out headline becomes the first ordinary fact with its label and `not shown` (counted toward the 12).
  A column of class 0 or 32 or more counts as left out (and `rows_table_told` refuses tables with class 0 or above 9 as `FACE_LIST_UNTOLD`).
  In a list, left out columns (including an `opens` link) are omitted; when no column remains, the title stands over literal `not shown` and
  the list is named nowhere.
- **Lists inside the thing.** At most 3 (`FACE_DETAIL_LISTS_MAX`), in ask order under all facts, using the phone form of `face_list` (rank 1 shown
  kinds: first 2 non-state on top, up to 2 more below with states first). With `opens`, the line is a borderless `Button` with `_go` and `to`
  bound to the link column plus `arrowForward`.
- **Removed thing.** `calm` binds to `/<name>/none` with `calm_t` bound to `text`.
- **Search bounds.** The rank loop scans `column_count` for 3 fixed ranks; list duplicate check compares at most 3 lists; list column selection
  scans `column_count` 3 times with `in_top` bounded by 2.
- **Measured size (`screenweight.kept`).** 9 facts and no list (with headline): 3,538 bytes (33 parts). 12 facts and 3 lists that open something
  (4 rank-1 columns each, with headline): 8,712 bytes (75 parts). Both fit under `FACE_DETAIL_KEPT_MAX` (9,000) and `FACE_DETAIL_PARTS_MAX` (80).

### What it does not do

- A list that is empty shows its title and nothing below.
- A fact without a value shows its label and nothing beside it.
- Tone of a state (values are plain verbatim text).
