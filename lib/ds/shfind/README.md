# lib/ds/shfind

Answers `grep` and `rg` from a tree in memory, without a process or a disk. Pure: no I/O, no allocation, no writable static data. It reads the tree
through a `treerows_port` and matches with `linematch`.

`shfind_begin(run, call)` takes the words of one command. `shfind_turn(run, budget, output, errors)` works until the budget is used up, and says:

| Answer | Meaning |
|---|---|
| `SHFIND_DONE` | the answer is complete, `exit_code` holds |
| `SHFIND_MORE` | the budget is used up; let others through and call again |
| `SHFIND_FULL` | one of the two texts has no room; empty it and call again |
| `SHFIND_NOT_OURS` | run the real program, and throw away what was written so far. This can also come after some output |

A budget of `SHFIND_PIECE` is 4 MiB. Bytes looked at, bytes written and steps of the matcher (16 for one) are paid from it. A run has about 45 KB, the
`linematch_memory` in the call about 385 KB. Several runs that take turns can share one memory. Keep both static. The memory is all zero before its first use.

## What is answered

| Word | Options |
|---|---|
| `grep` | `-n -i -l -L -c -r -R -E -F -w -x -v -o -h -H -q -s -m -A -B -C -e`, `--include`, `--exclude`, `--exclude-dir`, `--help` |
| `rg` | `-n -i -l -c -w -F -e -g -t -A -B -C`, `--files`, `--help`; types `c`, `py`, `md`, `sh` |

Exit codes: 0 found, 1 nothing found, 2 an error. `--help` prints a text of our own.

- **Order.** The byte order of the names, folder by folder, for both. This is `rg --sort path`; the real `grep` takes the order of the disk.
- **`.gitignore`** is not read: every file of the tree belongs to the version. `rg` leaves out hidden files as usual.
- **Binary** is a file with a zero byte. `grep` says in one line, among the errors, that it matches. `rg` does so for a file that is named, in the output,
  and leaves it out below a folder. `grep` leaves out a line that is not UTF-8 and says the same.
- **Another repository** in the tree is an empty folder.
- **`rg` without a path** reads the input when `has_input` is set, else the tree.

## What is not ours

Every other option (also `rg -U`), and what is unclear:

- a pattern that `linematch` refuses, `\d` in `grep`, a backslash inside of brackets in `rg`, and what only one of the two languages knows (`a+?`, `(?i)`);
- a glob with odd brackets, a comma or a brace in brackets, more than one `{}`, a `{}` without any way, or a `**` inside of a name;
- a path that leaves the tree, `lib//`, a link in a circle, more than four links to folders inside of each other;
- `rg` with a file `.ignore` or `.rgignore` at, above or below the place of the search, or with a file that begins with a byte order mark;
- a zero byte that first comes after 64 KiB; `rg` on a named binary file with `-c` or a pattern that is not plain;
- a sign beyond ASCII on which the programs may differ: next to the plain text of a pattern with a word edge (`-w`, `\b`), or in a line that `\w`, `\s`,
  `\d` or a named set looks at. Most letters, arrows and dashes are clear where they do not matter;
- a line that is not UTF-8 when `.`, `[^a]` and the like look at it, or when lines around it are asked for;
- `grep -q` or `-l` on a binary file together with `-m`, and `-o -v -x` together, where the real program is at odds with itself;
- a line so long that its bytes times the steps of the pattern are more than 32 Mi.

With `-i` the Kelvin sign and the long s do not count as `k` and `s`; the real programs take them.

## How it is fast

Each way of the pattern ("one or another") must contain some plain text. The longest such text is looked for in the whole file at once, by its two rarest
signs, 64 bytes at a time. Only lines that contain it are given to `linematch`. A pattern with a way without plain text, or with more than eight ways, is
matched line by line.

Measured over 89 MB in 13,145 files (the text of this repository, a part of it twice), one core of a workstation in use, `-O2`, best of seven runs, measured twice:

| Command | Time |
|---|---|
| `grep -rn WORD`, also with `-i` or `-w`, and `rg -n WORD`, nothing or little found | 14 to 19 ms |
| `grep -rnE 'one\|other\|third'` | 40 to 46 ms |
| `grep -rnE '[a-z]+_[0-9]+_test'` | 70 to 97 ms |
| `rg -n '[a-z]+[0-9]+x'`, no plain text but one sign | 0.4 s |
| `grep -rnoE '(int\|size_t) [a-z]+\('`, the plain text is a space | 2 to 2.5 s |

The longest turn on this tree took 7 ms, most took less than 3 ms.

A line is never split between two turns, so a very long line makes a turn longer. A line of 12 MB took 2 ms. The worst found is a heavy pattern
(`(x|x)+y`, 2 MB) on about the longest line it may have: 80 ms for this one turn. `grep -ow count` on one line of 1 MB with 100,000 matches takes 18 ms.
With `-o` and a pattern that must look at the rest of the line for every match (`x*y|x`) the time grows with the square of the line: more than 40 s for
1 MB, in turns of at most 26 ms.

## Tests

- `shfind_golden_test`: 257 command lines with the output of GNU grep 3.12 and ripgrep 15.0.0, whole and in pieces of one byte.
  `shfind_golden.py` writes them; ripgrep 14.1.1 gives the same file, but it does not know
  `*.env` as `sh`; we follow 15.0.0, and `shfind_rule_test` asks for it.
- `shfind_rule_test`: exit codes, counts, a word at every place of a block, which plain text a pattern needs, changes of a workspace, types, globs.
- `shfind_refusal_test`: what is not ours, and strange things that are.
- `shfind_turn_test`: pieces, two callers with one memory, full texts, long lines that are looked at once.
- `shfind_fuzz`: any command line, whole and in pieces; and `grep -c` with built patterns against `linematch` on every single line.
