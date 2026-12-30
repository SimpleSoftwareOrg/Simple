# screenline: read and write one instruction of a page change

Pure: no clock, no files, no state. It knows the form of a line, not the blocks it names or what it does to a sheet.

## Line

At most `line_max` bytes, words parted by exactly one space, no space at the ends, no control byte. Lines are parted by `\n`.
The limits come from the application (`screenline_limits`); none is a constant of this module. A limit of 0 refuses everything
(`line_max` 0 with reason 1, `lines_max` or `text_max` 0 with reason 4). The count of lines and the length of a whole change are
checked by the caller.

| Line | Fields |
|---|---|
| `move X top\|bottom Y\|.` | name X, side, target |
| `add X`, `add X top\|bottom Y\|.` | name, side, target |
| `close X` | name |
| `set X KEY VALUE`, `set . order standard` | name, key, value |
| `size X full\|half\|third\|standard` | name, value |
| `title WORDS`, `new PAGE WORDS` | words (name PAGE) |
| `drop`, `undo`, `standard` | none |
| `adopt NUMBER`, `rows NUMBER` | number, 1 to 4294967295, no leading zero |
| `from SOURCE` | name, names parted by dots, at most 48 bytes |
| `with ARG VALUE` | key, value |
| `columns A B ...` | words, names |
| `sort KEY up\|down` | key, value |
| `only KEY VALUE ...` | key, value (values parted by spaces, together at most 48 bytes) |

A name is `[a-z][a-z0-9_]{0,23}` without `__`. A value is `[A-Za-z0-9._-]{1,48}`. A title has 1 to 40 letters (code points) in at
most 88 bytes, valid UTF-8, nothing that shows as nothing or turns the reading direction except where an emoji has it.

## Functions

| Function | Result |
|---|---|
| `screenline_read(limits, text, &line)` | 0 and `line` set, else a reason of `screenreason.h`. With reason 2 `line.words` holds the word, only when all its bytes are printable ASCII |
| `screenline_write(limits, &line, &text)` | appends the line; true only when reading it back gives the same fields |
| `screenline_next(&rest, &line)` | the next line; false once all are given. A `\n` at the end gives one empty line |
| `screenline_is_name(text)` | the name form |
| `screenline_is_value(text)` | the value form: 1 to 48 of `A-Z a-z 0-9 . _ -` |
| `screenline_title(words)` | 0 or reason 18 |
| `screenline_copy_of(name, &block)` | `restock_2` gives 2 and `restock`; 1 without a copy sign (`_2` to `_9`); 0 for no name |

`left`, `right`, `into`, `share` give reason 3. Every other first word that is not in the table, `layout` too, gives reason 2.

## Reasons

`screenreason.h`: permanent numbers, only appended. The sentences are not here.
