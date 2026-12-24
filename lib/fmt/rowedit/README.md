# lib/fmt/rowedit

One row changes in a small shared table (`tools/evscopes.toml`, `.github/ci/quarantine.txt`), and nobody owns the file. The caller gives
today's version of the text and one row; the whole new text comes out. Pure: no I/O, no allocation, no writable static data.

| Kind | Fields | Does |
|---|---|---|
| `ROWEDIT_END` | `new_text`: a line, or a block of lines | puts it behind the last line |
| `ROWEDIT_LIST` | `key`, `new_text`: a string or an inline table | puts it at the end of the TOML list `key`, on a line of its own behind four blanks |
| `ROWEDIT_SWAP` | `old_text`, `new_text` | puts the new text where the old one stands |
| `ROWEDIT_DROP` | `old_text`, with or without `key` | takes out a whole line or block; with `key` an element of that list |

| Answer | `count` | Output |
|---|---|---|
| `ROWEDIT_CHANGED` | places the old text had | the new text |
| `ROWEDIT_SAME`: the row is in the text already, or a dropped one is gone | places found | the text as it is |
| `ROWEDIT_NOT_ONE_LIST` | lists of that name | nothing |
| `ROWEDIT_OPEN_LIST`: the list does not end | 1 | nothing |
| `ROWEDIT_NOT_ONCE` | places the old text has: 0, 2 or more | nothing |
| `ROWEDIT_AGAIN`: after the change the old text would stand there anew | 1 | nothing |
| `ROWEDIT_BAD_ROW`, `ROWEDIT_NO_ROOM` | of no meaning | nothing |

## Rules

- The output is appended to `into`. When a row is refused, `into` is as it was. `text` and the row must not lie in the room of `into`.
- The same row twice changes nothing. So a swap counts as done when no old text is left outside of the new one and the new text stands there.
- Two rows for the end or for lists come out the same in both orders, but for the order of the lines. That is why an element gets its own
  line and the closing `]` moves to the next one, and why the indent is four blanks whatever its neighbours have. A dropped element takes
  the blanks before it along when it ends its line. A swap over the place where another row lands may be refused afterwards.
- `systems` stands several times in `tools/evscopes.toml`, so a list row for it is refused; a swap does it.
- A name is looked for at the start of a line, without its table. Elements are compared byte by byte.
- This reads lists only, not all of TOML: no strings over several lines, no names in quotes.
- Whose row a dropped one was, and which files are shared tables, the caller knows.
