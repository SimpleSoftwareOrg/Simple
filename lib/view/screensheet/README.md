# lib/view/screensheet

The sheet: what one person, or the club, has arranged on one page, as text. This part reads and writes it; laying it out
and applying changes are later parts. Pure, no allocation.

## The text

Lines parted by `\n`, no `\n` after the last. An empty text is the empty sheet, which follows the standard. The known
lines stand in this order, each at most once except `set` and `size`:

```
title Friday at the desk
order tonight my_shifts restock coming
closed links
added restock
set coming rows 8
size restock half
```

| Line | Rule |
|---|---|
| `title WORDS` | as the title of an instruction (`screenline_title`) |
| `order NAME ...` | 1 to 40 names, no name twice |
| `closed NAME ...` | 1 to 40 names, sorted by bytes, no name twice |
| `added NAME ...` | 1 to 12 names, sorted, no name twice |
| `set BLOCK KEY VALUE` | at most 32, sorted by block, then key; `VALUE` as in an instruction and never `standard` |
| `size BLOCK full\|half\|third` | at most 40, sorted by block |

A known line is read strictly: one space between words, none at the ends.

## Unknown lines

A line whose first word is none of the six is kept, not read: it changes nothing and is written back after the known
lines, in the order it had. An empty line or a line that begins with a space makes the sheet unreadable.

The rule for later versions: a known word never gets a wider form. `size a quarter` makes the whole sheet unreadable for an
older build, title and order included. A new thing gets a new word, and its line stands after `size`, because an older build
moves unknown lines there; a word with its place further up would come back in the wrong order.

The room for these lines is the caller's: before reading, `core_buf_init(&sheet->kept, bytes, capacity)`. The room holds
`capacity - 1` bytes, the lines parted by `\n`. If they do not fit, `kept_over` is set, nothing is kept and
`screensheet_write` refuses, so a newer version's lines are never lost by writing.
A copied `screensheet` shares the room of `kept`: reading into the copy replaces the kept lines of the original.

## Functions

| Function | Returns |
|---|---|
| `screensheet_read(sheet, text, sheet_max)` | false when the text is longer than `sheet_max`, `sheet_max` is over 65,535 or the sheet is unreadable; `sheet` is then empty |
| `screensheet_write(sheet, sheet_max, text)` | appends the one normal text; false, leaving the content as it was, when `sheet_max` is over 65,535, `kept_over` is set, the struct would not read back, or the text is longer than `sheet_max` or does not fit. A buffer that was too small stays overflowed |

`sheet_max` is the application's (the club: 1,024).

## Sizes

`sizeof(screensheet)` is 6,664 bytes and one `core_buf_t` (5,768 while `size` held 12); `screensheet_shown` is 1,008 bytes.
Both are asserted.

A page with every list full (40 `order`, 40 `closed`, 12 `added`, 32 `set`, 40 `size`), without unknown lines:

| Names, keys, values, title | Bytes of text | Fits 1,024 (the club's `sheet_max`) | Fits 4,096 (the largest a stored event carries) |
|---|---:|---|---|
| the longest (24, 24, 48, 88 bytes) | 7,149 | no | no |
| 8 letters each | 2,653 | no | yes |

A sheet that does not fit is neither written nor read. Saying so to a person is the job of the change, a later part.
