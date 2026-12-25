# facelist: a list of rows on a page, and its sentences

## A general list (`face_list.h`, target `list`)

Builds an A2UI v1.0 list document directly from a told `rows_table`, in phone form (below 600 px) and wide form (from 600 px). Pure: no clock, no files,
no state of its own. All JSON is written through `lib/fmt/jw`; optional `arguments` are streamed from `lib/fmt/jpull`.

### Plan

| Kind | Shown | Least width (px) | Weight |
|---|---|---|---|
| `WORDS` | yes | 160 | 3 |
| `MOMENT` | yes | 144 | 2 |
| `STATE` | yes | 120 | 2 |
| `DAY`, `MONEY` | yes | 96 | 1 |
| `NUMBER` | yes | 64 | 1 |
| `CLOCK` | yes | 56 | 1 |
| `IDENTITY`, `LINK`, `SWITCH`, `PICTURE` | never | - | - |

| Rule | Phone (`room < 600`) | Wide (`room >= 600`) |
|---|---|---|
| Ranks | rank 1 only | ranks 1 and 2, table order |
| Excluded | kinds above, rank 3, classes in `classes_left_out` (same bits as `rows_bound`) | same |
| Capacity | top line: first 2 non-state; below: up to 2 lines, state first then others | at most 6 columns (`FACE_LIST_COLUMNS_MAX`) |
| Dropping | overflow counted in `dropped` | while count > 6 or sum + gaps (8) + arrow (48 if `opens`) + spare (24) + bar (16) > `room`, drop last rank 2, then last rank 1; first stays |
| Widths | `pixels` is 0 | split `room - gaps - arrow - 24 - 16` by weight; raise below least width from the widest column with surplus |

### Limits

- `room` from 200; `rows` from 1 to 40; `name` accepted by `screendoc_name_sound` (max 32); non-empty `read` and `title`.
- `table` must pass `rows_table_sound` and `rows_table_told`. `opens`, when set, needs a `LINK` column and an `id` column on the outer row.
- Output writes at most 25 parts (`FACE_LIST_PARTS_MAX`); on `FACE_LIST_TOO_LONG` or write failure, `out` is truncated back to its starting length.
- A document keeps at most 3,000 bytes of the renderer's room (`FACE_LIST_KEPT_MAX`, counted by `screenweight`): 1,619 with two columns that open something, 2,779 with six.
- 40 rows of six columns are more parts than one screen draws, and 40 rows of long words more than it stores: the page that shows the list makes it shorter
  and says how many more there are (`lib/view/blockpage`). A caller without that must ask for fewer rows.
- `answers` is no name for a list: the page keeps it for itself.

### What it does not do

- Tone of a state (cells are plain verbatim text).
- Headings of groups.
- Lists inside a row (outer shape columns only).
- The head of the wide form has no part above the arrow, so its labels stand a little to the right of their columns when rows open something; the parts a
  document may use have no empty spacer.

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
| `FACE_LIST_FOOT_BYTES` | `512` | nominal buffer size for a foot sentence |
| `FACE_LIST_THING_BYTES` | `80` | cleaned `thing` length; longer values are cut between code points and end with `…` within 80 bytes |
| `FACE_LIST_MORE_BYTES` | `64` | nominal buffer size for a `more` sentence |
| `ask` / `without` length | `1..400` bytes | printable UTF-8 on one line, no hidden signs, ends with `.` or `."`, one non-empty straight-quote pair, no `...` or `…`, no stray `{` or `}` |
| `{thing}` marks in `ask` | `0..2` | `without` may be empty only when `ask` has `0` marks; `without` holds no mark |

Outside `thing` text is sanitized before substitution: line breaks and control bytes become a single space, hidden signs are dropped except inside
an emoji (`json_utf8_in_emoji`), straight and curly double quotes become `'`, `{` and `}` are dropped, outer blanks are removed, repeated blanks
collapse to one, and broken UTF-8 becomes `?`. If an answer does not fit in `out`, `out` is truncated back to its prior length and the call returns `false`.
