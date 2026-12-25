# lib/fmt/buckread

Reads one BUCK file of this repository into rows, without the build tool and without a process. Pure: no I/O, no allocation, no writable static
data. A file is read whole or not at all.

## What is read

- `load("@gate//rules:c.bzl", "KIND", ...)`, `KIND(name = value, ...)` with a kind loaded above, `NAME = list`, comments. A statement
  begins at the start of a line, and nothing but a comment stands behind it. Line ends are free only inside of brackets.
- The kinds: `c_library`, `c_test`, `c_fuzz`, `c_embed`, `c_binary`.
- A value: a string in `"`, a whole number up to 64 bits, `True`, `False`, or a list. A list is one or more parts joined by `+`: `[...]` of strings,
  a named list from above, `glob([...])`, `glob([...], exclude = [...])`.

## The rows

A target has its kind, name, line and arguments; an argument its name, line and items. `srcs`, `headers`, `deps` and `exported_deps` must be lists
and have a field of their own; every other argument is `BUCKREAD_OTHER` and keeps its name. `list` is false for a single value, which has one item.
`buckread_find` gives the first argument with a field, or NULL.

| `sort` of an item | Stands for | Fields |
|---|---|---|
| `TEXT` | a string | `text` |
| `PATTERN`, `LEFT_OUT` | a pattern of a glob, one of its `exclude` | `text`; `glob`: the number of the glob in this file, from 1 |
| `LABEL` | an entry of `deps` or `exported_deps` | `cell` (empty: our own), `package`, `text`: the name |
| `NUMBER`, `TRUTH` | a number; `True` is 1, `False` 0 | `number` |

Labels are full: in the package `lib/a` both `:a` and `//lib/a` become `//lib/a:a`. An `@` before the cell is taken off. `buckread_same` compares two
labels, `buckread_label` makes one from a text. `package` is the folder of the file, without `/` at either end, empty for the root; it is taken as given.

All text points into `text` or `package` of the call: both must stay as long as the rows are used. The items of a named list are kept too, so
`items` may be more than the arguments use.

## Refusals

`word` is the place where reading stopped: a run of letters, digits and `_`, or one other byte, and empty at the end of the text. After a refusal
`targets`, `arguments` and `items` are 0, and what stands in the memory means nothing.

| Code | When | `word` |
|---|---|---|
| `NOT_OURS` | any other form: `if`, `for`, `def`, `select`, another file in `load`, `'`, `\` in a string, a line end or a zero byte in a string; a tab, `\r` or a zero byte outside of strings and comments | as above; an unknown name or a string that `load` does not know: itself |
| `TWICE` | a target, an argument of a target or a named list stands there twice | the name |
| `NO_NAME` | a target without `name`, or with an empty one or one that is no string | the kind |
| `BAD_LABEL` | no name, two `:`, an empty part or `...` in the package, `...` as the name, a sign other than letters, digits and `_` in the cell, an `@` alone, a glob | the entry; `line` is that of the argument |
| `FULL` | a room of the memory is used up, or more than 4,096 targets | empty |
| `TOO_LARGE` | more than 1 MiB; nothing was read, `line` is 0 | empty |

## Not here

Finding the files of a glob, the graph, other dialects. It does not judge whether a file, a dep or an argument exists, and it does not know the words
that the build tool reserves: `if = []` is a list with the name `if`.

## Compared

Main `ec4bf67d3`, 25 December 2026: 824 files, 6,999 targets, 31,703 lines of rows, each the same as from Python's own parser. The largest file had
62,336 bytes. Room for 4,096 targets, 65,536 arguments, 65,536 items and 64 names was enough for each.
