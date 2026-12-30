# lib/fmt/testrows

Reads the files that a test, a fuzz run, Buck2, the quick check of the gate and clang leave behind, and gives rows of one form: which test, what
became of it, where, and up to 400 bytes of text. Pure: no I/O, no allocation. It does not judge and shows nothing.

`testrows_begin`, then `testrows_feed` with pieces of any size, then `testrows_finish` until it is false. `feed` is true when a row came out: use
it and call again with the same rest. A row points into the scan and holds until the next call.

**A file is good only when all its rows are read, those of `finish` too, and none of them is of the kind `END`.** An `END` row is always the last
one, always `not_run`, and says why: the file is empty, cut off, cannot be read, or contradicts itself. The rows before it stay what they are.
There are two exceptions. `COMPILER` never has an `END` row, so its rows, or none, never say that a text is good. A `FUZZ` text that begins with
`fail ` gives only its red row (`fail`, `crash` or `timeout`), also when the rest is cut off or says something else.

| Form | Written by | Rows | How it is known to be whole |
|---|---|---|---|
| `TESTS` | `c_test`, `results.jsonl` | one for each test | the last line, with the numbers of tests and passes |
| `FUZZ` | `c_fuzz`, the file `verdict`, then `report.txt`, fed as one text | one | a pass needs `pass` alone in the first line, the same word at the end of the `fuzz: ` line, and below it no reproducer and no line with `ERROR: ` or `runtime error: ` |
| `REPORT` | Buck2, `--build-report` | one for each target, then one for each different error | whole JSON with `strings`, `truncated` false, `success` fits the targets |
| `CHECKS` | `tools/edit.sh` of the gate, one JSON line for each check | one for each check | each line by itself only, see below |
| `COMPILER` | clang and the linker, the text of their errors | one for each line with an error | it is never known |

| Status | From |
|---|---|
| `pass`, `fail` | what the file says; `fail` also when the kind of a failure is not known |
| `crash` | a reason that begins with `killed by signal` or `exited `; a reproducer `crash-` or `oom-` |
| `timeout` | a reason that begins with `timeout after`; a reproducer `timeout-` |
| `skip` | a check that says `nothing`: there was nothing to judge |
| `not_run` | a check that did not run, says an unknown word, or says `green` or `nothing` and has findings; a target that was not built because of another one; each `END` |
| `left_out` | never from here. The engine writes such rows itself, for what it did not pick |

Paths below the root that was given lose it, in texts, names of errors and files. A place in a macro is the one that clang names in the error
itself, in a header it is the header. For a fuzz run it is the first of the first three frames that has a line.

## What it cannot know

- `CHECKS` has no last line. A line that is cut is seen, but whole lines that are missing are not. The caller knows which checks it asked for.
- `COMPILER`: an error is a line `HEAD: error: ` or `HEAD: fatal error: `, where HEAD has no blank outside of a name like `<command line>`, or a
  line that begins with `error: ` or `fatal error: `; such a line has no place. Other errors give no row: those in a path with a blank, those
  that LLVM writes without the word, and texts with colours. So no row, also for an empty text, never means "it compiled". No row says `pass`.
- `TESTS` and `FUZZ` hold no times. Only a check has one (`has_time`).
- The texts of a report stand at its end, so its errors are held: 32 of them. `errors_left` counts how often one found no room. The targets are
  all there, so a target that failed is still seen.
- An error that stops many targets is one row, under the target it belongs to. Two errors are the same when target, category and identifier are the
  same; without a category and an identifier, when the message is the same too.
- A line of a compiler or fuzz text counts with its first 65,536 bytes. A longer text in a report is as if it were not there.
- A line of tests or checks cannot be read when a word this module needs stands in it twice, or has a value above 1,024 bytes.

A scan has 142,840 bytes and lies in static memory of the caller, never on the stack.

The forms are those of the pinned versions: clang 19.1.7 (`gate/docs/toolchain.md`), the Buck2 of `gate/tools/buck2.version`, `gate/docs/ctest.md`.
The form of `tools/edit.sh` is the planned one; the program does not exist yet. All names in the files under `tests/` are invented.
