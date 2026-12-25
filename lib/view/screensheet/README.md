# lib/view/screensheet

The sheet: what one person, or the club, has arranged on one page, as text. The module reads and writes it, lays a page out from it
and applies one instruction to it. Pure, no allocation.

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

**One arrangement has one text.** A closed block stands in `closed` alone: a sheet that names it in `order` or `added` too is not a
sheet, because it would mean the same page as the sheet without it. With an `order`, a change writes the whole page as it then
stands, new blocks of the owners too. Names of the old `order` that are not on the page just now (gone from the program, or taken off
by an owner) stay behind their nearest forerunner of the old `order` and come back there. On a page without a standard (one's own),
`order` is always written and `added` names every block.

What gives way when room is short: first the new blocks, which stay out of the `order` and keep their mark, as they do while the page is
over its `most`. Only a new block the instruction names goes in. Then the blocks of the standard that are not on the page: they lose
their place, no more. A block the person added never leaves `added`, also not while it is missing; the change is refused with reason 17
instead. Only 40 other names on the page can cost it its place.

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

| Function | Does |
|---|---|
| `screensheet_lay(stand, laid)` | `laid->base`: the page of the club (compiled order, then the club's sheet). `laid->shown`: with the person's own sheet over it. `over` counts names past 40, which are not shown |
| `screensheet_apply(asked, instruction, room, text)` | the sheet after one instruction, appended to `text`. False: nothing is appended and `room->fault` says why |
| `screensheet_says(fault, text)` | the sentence for a refusal; false for a reason that is not of this module |
| `screensheet_row_of`, `screensheet_setting_of`, `screensheet_value_fits` | a block by name (copies too), its setting by key, whether a value is allowed |

## Laying

Names of `order` that are in the program, not closed, and of the page below or `added`. Then each other block of the page below stands
behind its nearest forerunner, marked new when there is an `order`. Then the rest of `added`. A page without a standard takes every
name of its `order`. Rights are not here. Renames are not here yet: they belong in this module, in `screensheet_lay` and
`screensheet_apply`, not into `screenmerge`, or a change would write the old name again.

## One instruction

`move`, `add`, `close`, `set`, `size`, `title`, `undo`, `standard`. The words `new`, `drop`, `adopt` and those of lists belong to the
caller and are refused. The caller has already looked whether the person may see the named blocks: this module knows no rights, and its
sentences never list blocks. `present` that cannot be read, or is longer than `sheet_max`, is never taken for empty: every change is
refused with reason 42, and only `undo` and, on a page of the club, `standard` work.

- `undo` gives `before` back byte for byte, whatever it holds. `standard` gives the empty sheet.
- Every line can be taken back, also for a block that is closed or gone: `set X KEY standard`, `size X standard`, `close X` for a name in
  `order` or `added`, and `add X` for a closed block that is gone (its `closed` goes, nothing is added).
- A block with `needs_place` and a list of pages stands only on these pages, and where the standard has it; every other block
  stands anywhere.
- A number is written without leading zeros. Values from a read are not checked here.

Refused before anything is given back:

| More than | Reason |
|---|---|
| the page's `most` blocks, at most 40 (`order`) | 14 |
| 40 `closed`, 12 `added`, 32 `set`, 40 `size` | 44, 45, 46, 47 |
| `sheet_max` bytes, never over 4,096 | 17 |
| what can be read, or the room for unknown lines (only `undo` and `standard` work then) | 42 |

A page is judged after the instruction. A page that a release has brought over its `most` takes `close` always. Any other change is taken
only when the page fits again, or when it makes the person's own text shorter; that is never refused, also not at the byte limit.

A refusal names a way ("Close one first.") only after that way was tried on the same sheet and accepted. If the usual one is refused,
`room->fault.way` holds another one or none, and `screensheet_says` says so. After a refusal the rest of `room` holds the last try.
`text` needs room for `sheet_max` bytes and one more; too little is refused with reason 17. Weight and reads of a page and changes of
several lines are not here yet.

## Sizes

`sizeof(screensheet)` is 6,664 bytes and one `core_buf_t` (5,768 while `size` held 12); `screensheet_shown` is 1,008 bytes.
Both are asserted.

A page with every list full (40 `order`, 40 `closed`, 12 `added`, 32 `set`, 40 `size`), without unknown lines:

| Names, keys, values, title | Bytes of text | Fits 1,024 (the club's `sheet_max`) | Fits 4,096 (the largest a stored event carries) |
|---|---:|---|---|
| the longest (24, 24, 48, 88 bytes) | 7,149 | no | no |
| 8 letters each | 2,653 | no | yes |

A sheet that does not fit is neither written nor read; a change that would make one is refused with a sentence.
