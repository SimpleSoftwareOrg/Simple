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
| Excluded | kinds above, shares (in no list), rank 3, classes in `classes_left_out` (same bits as `rows_bound`) | same |
| Capacity | top line: first 2 non-state; below: up to 2 lines, state first then others | at most 6 columns (`FACE_LIST_COLUMNS_MAX`) |
| Dropping | overflow counted in `dropped` | while count > 6 or any kept column gets less than its least width by the rule above, drop last rank 2, then last rank 1; first stays |
| Pairs (`words_of`) | value wins at rank 1, else words at rank 1 | same for rank 1; at rank 2 value wins when words are also rank 2; both share a class so never half left out |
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
- Search bounds: column planning scans the column table once (plus at most 5 drops over at most 6 kept columns); pair lookup scans `column_count` for columns of the table schema; text cleaning and validation scan each input once (with a fixed 13-entry quote table and O(1) emoji neighbor checks in `jutf8`). Shared sign reading lives in `src/face_list_clean.c` (target `list_clean`, visible only inside this package).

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

- **Name for the title (`face_detail_name`).** `headline` names the `WORDS` column that names the thing (any other kind or missing column is `FACE_LIST_WRONG_ASK`). It is never a fact and never stands in the document. `face_detail_name` cleans the first row's cell in one pass (using `list_clean`) to at most `FACE_DETAIL_NAME_BYTES` (159) bytes: breaks and controls become one space, repeated spaces collapse, outer spaces go, hidden signs go except inside an emoji, broken UTF-8 becomes `?`, quotes and braces stay. Longer names are cut between two letters (never inside a multi-sign emoji) and end with `…` within 159 bytes. It returns `false` leaving `out` unchanged when `headline` is absent or left out, there is no row or cell, nothing readable remains, there is no room, or an argument is NULL.
- **Facts.** Shown kinds of the thing's shape (`WORDS`, `NUMBER`, `MONEY`, `DAY`, `MOMENT`, `CLOCK`, `STATE`; never a `SHARE`, which is not words), rank 1 then rank 2 then rank 3,
  table order within each rank, at most 12 (`FACE_DETAIL_FACTS_MAX`); overflow is counted in `dropped`. Identities, links, switches and pictures
  are never shown. Each fact is a `Row` with a literal `caption` label (weight 1) and a `juiVerbatim` value bound to the column (weight 2).
- **Pairs (`words_of`).** In the facts, a value whose words column is also there (and is not `headline`) is shown by its words column in the
  place and with the rank of the value; the value is not in the document and the pair counts as one fact for the 12 and for `dropped`. In an
  inner list the pair is one candidate: the value is taken when its rank is 1, else the words when their rank is 1.
- **Left out classes.** Same bits as `face_list_ask`. A left out column leaves no trace: neither label nor words nor gap, not in the plan and
  not counted in `dropped`. A left out `headline` gives `false` from `face_detail_name`. A list of which no shown rank-1 column remains omits
  its title and every part. A left out link omits the button and arrow. When nothing is left to show (no fact and no open list line), the
  answer is `FACE_LIST_NO_COLUMN`; faults of the ask (bad headline, unknown list, wrong link, no id) still come first.
- **Lists inside the thing.** At most 3 (`FACE_DETAIL_LISTS_MAX`), in ask order under all facts, using the phone form of `face_list` (rank 1 shown
  kinds: first 2 non-state on top, up to 2 more below with states first). With `opens`, the line is a borderless `Button` with `_go` and `to`
  bound to the link column plus `arrowForward`.
- **Removed thing.** `calm` binds to `/<name>/none` with `calm_t` bound to `text`.
- **Search bounds.** The rank loop scans `column_count` for 3 fixed ranks; pair lookup scans `column_count` for the table schema; list duplicate
  check compares at most 3 lists; list column selection scans `column_count` 3 times with `in_top` bounded by 2; `face_detail_name` walks the
  name once and stops once output exceeds 159 bytes (with O(1) emoji neighbor checks in `jutf8`).
- **Measured size (`screenweight.kept`).** 9 facts and no list: 3,419 bytes (32 parts). 12 facts and 3 lists that open something
  (4 rank-1 columns each): 8,593 bytes (74 parts). Both fit under `FACE_DETAIL_KEPT_MAX` (9,000) and `FACE_DETAIL_PARTS_MAX` (80).

### What it does not do

- A list that is empty shows its title and nothing below.
- A fact without a value shows its label with nothing beside it, so a view whose column can be empty writes calm words into the cell itself ("no category").
- Tone of a state (values are plain verbatim text).
