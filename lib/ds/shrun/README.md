# lib/ds/shrun

Carries out the program that `lib/fmt/shline` read, step by step, without a shell. Pure: it stores nothing and starts nothing. Words come from a table of the caller (`shrun_call.words`), files from the caller's tree (`shrun_call.tree`, a `treerows_port`), and one line gives one list of changes at its end.

## Answers

| Answer | Meaning |
|---|---|
| `SHRUN_DONE` | Ready; read `shrun_result` and `shrun_change_count` / `shrun_change_at` |
| `SHRUN_MORE` | The budget is used up; call `shrun_turn` again. `SHRUN_FULL` is only returned by a word |
| `SHRUN_NOT_OURS` | The whole line goes to the box. Count of changes is 0 and no text is returned |
| `SHRUN_STOPPED` | A limit was hit. Exit code is 1, the reason is the last line of errors, count of changes is 0 |

## Joining a word (`shrun_tool`)

A caller joins words with `shrun_word` entries (`name`, `tool`, `changes`). `shrun` itself knows no word.

- `begin`, then `turn` until it is not `SHRUN_MORE` or `SHRUN_FULL`, then `end`, then `change` for `0` to `changes - 1`.
- After `SHRUN_NOT_OURS` nothing more is asked.
- Texts in `shrun_ask` and in a returned `shrun_change` hold until the next `begin`.
- Words read the overlaid tree through `shrun_tree_find`, `shrun_tree_list`, and `shrun_tree_bytes` with `ask->tree`. This avoids wrapping `call->tree` in a second `treerows_port` (which triggers `indirect-cycle-possible` at L3).
- `used_input` tells whether the word read its input. When `changes` is false, `change` is never asked.
- `end->work` reports the work the word did (in budget units; 0 counts as 1) and is taken from the budget when the word ends. A word that does not set `work` stays right, only uncounted (charged as 1).
- `SHRUN_FOLDER` remembers a folder with all folders above it (for example `mkdir -p`) until the end of the line and is never given out. `SHRUN_NOTE` (at most 1,024 bytes) is given out behind all files so a completion note acts only after edits are stored; a change behind a note stops the line.

`shrun` is about 52 MB; keep it `static` in callers. `shrun_begin` resets counts and active tables without clearing the whole struct.

## Not ours, although bash can

- A variable that the line did not set, or setting a forbidden variable (`IFS`, `PATH`, `PWD`, `BASH*`, `LC_*`, `EPOCH*`, `COMP_*`, and similar).
- A value for one command other than `LC_ALL=C`, `LANG=C`, or `LC_COLLATE=C`.
- Two readers of one non-empty input (for example `(cat; cat) < a.txt`).
- Reading a file that is being written and has bytes, also bytes that the running word gave out in this very turn (including when a word reports `used_input` for an inherited file input snapshotted at 0 bytes), or opening for writing, changing or removing a file that is already open (also as an input of the command or an enclosing form; two inputs of the same file stay allowed, and reading an already-open write file stays allowed when it has 0 bytes and nothing was written to it before the word ends).
- A folder in which the line left no file, also one that the line itself made (`mv lib/deep new; rm new/*`): `<` from it, `>` to it or into it, `shrun_tree_find` on it (for example as the target of `mv` or `cp`, also after `rm -r d`, or as a parent part when a word checks a path below it), a file that a word puts in its place, its name behind a pattern (`echo l*b/deep`), and listing the folder above it. The same listing with a remembered folder that has no file yet.
- Links, other repositories, `..`, `/dev/*` other than `/dev/null`, and paths outside `place`.
- A form (`(...)`, `for`, `if`) whose redirect file cannot be opened.

## Other than bash

- A folder in which the line left no file is not there for `shrun_tree_look`, though a file that a word puts into it without calling `shrun_tree_find` on it is taken. A word that calls `shrun_tree_find` on that folder gets `SHRUN_NOT_OURS`, so the whole line goes to the box (for example `rm lib-a/*; mv lib/deep lib-a`, `rm lib-a/*; cp -r lib/deep lib-a`, `mv lib/deep new; rm new/*; mv lib-a new`, and also `rm -r d; mv e d`).
- A remembered folder stays until the end of the line; a word has no way to take it back.
- Stages of a pipe run one after the other, so all error lines appear in stage order, and a later stage that writes a file which an earlier stage reads (`cat < a.txt | upper > a.txt`) writes what was read; bash mostly leaves the file empty.
- A last stage of a pipe without a command whose `<` cannot be opened (`true | A=1 < nope`) gives status 1; bash gives 0.
- `shrun_show` puts output before errors. When together they exceed 65,536 bytes, it keeps the first and last 32,000 bytes (aligned to a line break within `SHRUN_NEAR` bytes of the cut, else a UTF-8 boundary) with a summary line naming how many bytes and lines were left out.

## Limits

| Constant | Limit |
|---|---|
| `SHRUN_FRAMES` | 32 active frames |
| `SHRUN_CAPTURES` | 64 active captures |
| `SHRUN_VARIABLES` | 64 variables |
| `SHRUN_VALUES` | 65,536 bytes of variable names and values |
| `SHRUN_CHANGES` | 512 changed paths |
| `SHRUN_NOTES` | 16 notes (1,024 bytes each) |
| `SHRUN_FOLDERS` | 64 remembered folders |
| `SHRUN_TURNS` | 10,000 loop turns |
| `SHRUN_PIPE` | 16,777,216 bytes per pipe capture |
| `SHRUN_POOL` | 33,554,432 bytes for captures and inputs |
| `SHRUN_MADE` | 16,777,216 bytes of made file contents |
| `SHRUN_WORDS` | 8,192 expanded words at one time |
| `SHRUN_ARGUMENTS` | 4,096 words for one command, and 4,096 choices of the braces in one word (`{,}` gives choices without a word) |
| `SHRUN_LETTERS` | 1,048,576 bytes of expanded word letters |
| `SHRUN_TEXT` | 65,536 bytes for one field or text |
| `SHRUN_PARTS` | 16 path parts in a pattern (at most 8 active) |
| `SHRUN_CHUNK` | 16,384 bytes per word output chunk |
| `SHRUN_STEP` | 64 budget units per step |
| `SHRUN_SHOWN` | 65,536 bytes shown whole by `shrun_show` |
| `SHRUN_SIDE` | 32,000 bytes kept on each side when cut |
| `SHRUN_NEAR` | At most 4,096 bytes dropped from a side to align to a line break (`find_end` also inspects the byte immediately before `SHRUN_SIDE - SHRUN_NEAR`, 4,097 bytes; `find_begin` inspects 4,096 bytes from `start`) |

One step may be longer than the budget: a pattern over the whole tree, the digest of a file of 16 MiB. What a step copies, moves, hashes, lists and expands is taken from the budget, so a turn ends behind the step that used it up.

## Tests

| File | Covers |
|---|---|
| `tests/shrun_golden_test.c` | 102 command lines against bash with large budget and budget 1 |
| `tests/shrun_line_test.c` | Pipes, joins, loops, not-ours cases, links, open files, empty folders, notes, modes, line input |
| `tests/shrun_limit_test.c` | Loop turn cap, nested captures, repeated writes, 16 MiB pipe, what is taken from the budget, choices of braces, variable and file count limits |
| `tests/shrun_show_test.c` | Whole output, line-aligned truncation, errors, UTF-8 boundary cuts, far line breaks |
| `tests/shrun_empty_test.c` | Emptied folders, of the caller and of the line itself: target of `mv` and `cp -r`, redirects, patterns; folders that never had files, deleted files |
| `tests/shrun_order_test.c` | Open input files guarded against write or change; multiple changes from one word keeping old made bytes |
| `tests/shrun_fuzz.c` | Raw lines and generated grammar lines comparing budget 1, big budget, and `( LINE )` |

Regenerate `tests/shrun_golden.c` with `python3 -I -B tests/shrun_golden.py FOLDER`. A command there may write files of at most 1 MiB and has 10 seconds; then all that it started is ended.
