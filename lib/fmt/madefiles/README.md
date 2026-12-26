# lib/fmt/madefiles

Which files of a repository a program makes, and whether a list of conflicts touches only those. Such files are made
again and never joined as text. Pure: starts no program, reads and writes no file, no memory of its own.

## The table

A text file, here with `<tab>` for the tab. Each line ends with a line feed, the last one too. No comments, no empty lines.

```
docs/list.md<tab>//docs:list
gen/<tab>//gen:all
gen/notes.md<tab>-
gen/wire/<tab>//gen:wire
```

| Part | Rule |
|---|---|
| path | a file, or a folder with `/` at its end; 1 to 255 bytes without that `/`; relative; no empty part, `.` or `..`, no control character |
| target | what makes it: 1 to 255 printed ASCII signs, no blank. It begins with `-` only when it is `-` alone: written by hand |
| lines | at most 256, each path once; `gen` and `gen/` are two paths |

`madefiles_read` gives the rows, or the fault and the number of the first wrong line, and then an empty table: one wrong
line refuses the whole table.

## The answer

`madefiles_sort` takes the table and the paths in conflict.

| Kind | Meaning |
|---|---|
| `MADEFILES_NONE` | the list is empty |
| `MADEFILES_ALL_MADE` | `targets` has what to run, each once, in the order in which the list needs them |
| `MADEFILES_REAL` | `real` is the first path that no program makes; there are no targets |

- **The table and the program that makes the files come from the tree ahead, never from the change.** Else a change could
  declare its own files as made. The caller hands both in; this package cannot see where a text came from.
- **What nobody reads must be compared.** A landing accepts another content than the reviewed one only for paths of this
  table. So a required check of the repository must make these files again and compare them. Without it the table is a hole.
- **The list must be whole.** A real conflict that was cut off its end is not seen here. Who cut a list treats it as real.
- **The longer path wins**, in any order of the lines. A file with `-` in a made folder is written by hand, so a conflict in
  it is real. A folder in a folder can have a target of its own.
- **What is not in the table, or breaks the rules for a path, is real:** `gen/../src/main.c` is not in `gen/`.
- Texts in the table and the answer point into what the caller handed in. A table takes 8 KB, an answer 4 KB.

Not here: running a program that makes files, writing files, the table of a real repository.

Tests: `madefiles_read_test` the form and its limits, `madefiles_sort_test` the answers, `madefiles_fuzz` any table, and any
list against a second computation that walks the path instead of the table.
