# lib/fmt/includes

Says which headers a C file can need, from its text alone. No compiler runs and no `#if` is judged: the lines of all branches count. Pure: no
I/O, no allocation, no writable static data.

| Function | Gives |
|---|---|
| `includes_read` | the rows of one text, in its order |
| `includes_find` | the file of the tree that a row means: a quoted name next to the file first, then from each root; an angled one only from the roots |
| `includes_closure` | the file and all headers behind it, each once, also when they include each other |

| Kind | What stands there | `name` |
|---|---|---|
| `QUOTED`, `ANGLED` | `#include "..."`, `#include <...>` | the text between the marks |
| `UNCLEAR` | an include whose file the text does not say: a macro, no name, a name that does not end in its line; `#include_next`, `#import` | empty, or the word |
| `ASKS` | `__has_include`, `__has_include_next`, `__has_embed` | the word |
| `EMBED` | `#embed` | the word |
| `BINARY` | `.incbin` or `.include` in a string: the assembler reads a file | the word with its point |
| `CLOCK` | `__DATE__`, `__TIME__`, `__TIMESTAMP__` | the word |

All kinds above `INCLUDES_ANGLED` are **unsafe**: never say "nothing changed" for such a file, and give its compile all headers of the package
and its deps. Without an unsafe row the answer may hold more than the compiler reads, never less, but for the holes below.

- **Holes: words.** A word that is put together or spelled in another way gives no row: `".inc" "bin"`, `__DA ## TE__`, `"\x2eincbin"`, `.INCBIN`,
  or a `.incbin` that a macro makes a string with `#`.
- **Holes: texts.** The text is read as C17 without trigraphs. These (`??=`, `??/`, `??'` and the others), the `'` inside of numbers (C23) and
  `R"(..)"` (GNU) are not known: with one of them an include can be missed, or get a wrong name, without a row. So it is with `\`, LF, CR in this
  order: it is read as gcc does, clang differs.
- **Holes: other ways to a file.** `#pragma GCC dependency "..."` gives no row, and an `-include` in the flags does not stand in the text.
- Comments, strings and signs in `'..'` are understood. `\` at the end of a line joins it with the next one everywhere, also when blanks
  stand between the two. A string that is not closed ends with its line.
- LF, CR LF and a CR alone end a line. A UTF-8 byte order mark at the very start is passed over.
- `#` or `%:` begins a directive when only blanks and comments stand before it. The rest of its line is read like any other text.
- `name` points into the text; the text of a joined word still holds its `\`. `line` counts from 1.

## Paths and the port

`has` says whether a file is there, `read` gives its bytes, which must stay until the next `read`; `has` must not touch them. All paths begin at
the root of the tree. `roots` are the folders in which names are looked for, usually the empty text first. `.` and `..` are worked out. A name
that leaves the tree, begins with `/` or gives more than 255 bytes is not found there. A found path ends with a zero byte.

## The closure

Entry 0 is `start`, a path without `.` and `..`. `from` is the entry that named a file first, `line` the line there. A name that no root has is an
entry too, as written and with `there` false: headers of the system and headers that the build makes. `unsafe` and `unsafe_line` are the first
unsafe row of that file. `includes_needs` is about 680 KB; keep it static.

| Code | Meaning |
|---|---|
| `READ` | all is there |
| `FULL` | more rows than `room` (the first ones are there); in a closure more than 1,024 rows in a file, 4,096 files or 524,288 bytes of names |
| `TOO_LARGE`, `NOT_TEXT` | more than 16 MiB; a zero byte |
| `GONE` | `read` did not give a file |

When a closure is refused, `count` is the number of the entry where it stopped.

## Checked

With 200 files of this repository on 25 December 2026: `cc -MM -MG` named 5,450 headers. The closures held all of them, and no other file of the
tree. No file of the repository had an unsafe row. `tests/includes_fuzz.c` compares each text with a second, slow reader.
10,000 made-up texts with these line ends (no CR behind an LF) were also given to gcc 16 and clang 22 (`-std=c17 -M -MG`): in the 8,782 that
they accept, no header was missing.
