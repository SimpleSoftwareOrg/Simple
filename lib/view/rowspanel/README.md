# `lib/view/rowspanel`

A list becomes a panel by filling a table: machines, accounts, runs, alarms, a queue. Pure; the caller owns the memory (one `rowspanel_room`
for all lists of a page) and gives all words. It draws with the pen of `lib/view/panels`.

```c
static uint32_t draw_alarms(panels_pen *pen, const void *context) {
    const my_page *page = context;
    rowspanel_list list = my_words;
    list.rows = page->alarms;
    list.row_count = page->alarm_count;
    list.total = page->alarm_count;
    return rowspanel_draw(pen, &list, page->room);
}
```

In the table of `lib/view/panels` the panel has `.parts_max = ROWSPANEL_PARTS_MAX` and `.scrolls` stays false. A panel that has never been opened
is not drawn; once opened, `lib/view/panels` keeps drawing it until a full rebuild drops it. `tests/rowspanel_sample.c` has six lists; one more
costs about 20 lines.

| Form | What it is |
|---|---|
| `ROWSPANEL_LINE` | one line: the sentence and the count |
| `ROWSPANEL_LIST` | the line, a `StateRow` for each row, the last line. With `open` a row sends an action |
| `ROWSPANEL_TABLE` | the line, a `DataGrid` with 1 to 5 `columns`, the last line. **No press on a row:** a grid sends its one action also when a column is sorted |

A change of form sends the whole page anew only when it removes parts (`LIST` or `TABLE` to `LINE`, `LIST` to or from `TABLE`, or fewer table
columns). New rows never do that.

## States

The state of a row gives its sign, its tone and its place. This is the only table of its kind.

| State | Sign | Tone | Place |
|---|---|---|---|
| `ASKS`, `REVIEW` | `question`, `review` | `warning` | 1, needs a person |
| `BROKEN`, `STUCK`, `UNKNOWN` | `failed`, `stuck`, `info` | `error`, `error`, `warning` | 2 |
| `RUNS` | the sign of the list's `thing` | `accent` | 3 |
| `WAITS`, `DONE`, `CALM` | `waiting`, `done`, the sign of the `thing` | `quiet`, `success`, none | 4 |

Inside a place the order of the caller counts, so a new time or a new note moves no row. **Every state but `CALM` needs a word**: the row's own
`label`, or `words[state]`. A colour alone says nothing.

## Unknown and empty

`news` has the time of the last news, the time now and for how long news are good, all in ms. When they are older, when there never were any
(`heard` is 0), or when they come from further ahead than that, the first line says `unknown` with the sign `info`, it has no count, and rows
of the places 3 and 4 get sign `info` and tone `quiet`. So old figures never look like all well. With news and `total` 0 the first line says
`empty`. A table without shown rows has the same two sentences as `emptyText`: `empty` with good news, `unknown` with old ones.
Whether `says` is true ("All 8 are well") is the caller's business. With good news the sign beside it is that of the first row shown when this row
has place 1 or 2; otherwise it is the sign of the list's `thing`, without a tone.

## Limits

- 48 rows are sent. `total` may be larger than `row_count`; then the rows handed over are the first ones. The last line is `more` with the
  number for `#` and sends the action `all`.
- The actions: `open` with `row` (the row's `key`), `all` without a context. Check the right and the key again when they arrive.
- Bytes: title 96, note 120, label and time 24, sentence 160. A longer text is cut and ends with `…`. Quotes and backslashes count twice. A sign
  that cannot be read, or that hides or turns text, becomes `?`; a line break becomes a blank.
- A key has 1 to 64 visible ASCII signs without blank, quote and backslash, one for each row. It is never cut.
- `share` and `due` are 0 to 1,000 and are shown only with their bit in `has`; `due` only beside a share.
- 48 rows are at most 22,033 bytes of JSON. A list has at most 54 parts, so `lib/view/panels` has room for the parts of 8.
- **The data of the renderer are full earlier.** JUI (`docs/limits.md`) holds 2,047 values and 32,768 bytes of keys and strings for all lists of
  all its surfaces together and answers `DATA_ERROR` above that. An object, a list, a text and a number are one value each. Each key and each
  string takes 8 bytes and its length rounded up to 4; the names of the fields count again in every row. Calculated from that, not run in JUI:
  48 rows with all ten fields are 529 values, so 3 such lists fit by number. By bytes it is 2, when key, title, note, label and time have
  together at most about 90 bytes in a row, and 1 when every text has its full length (25,728 bytes). Closed panels that were open before count too.
- What only a programmer can get wrong (no word for a state, a bad key, `more` without `#`, `total` below `row_count`) is `A2UI_VIEW_BAD_ARG` for
  the whole page. No text of a person can cause it.
