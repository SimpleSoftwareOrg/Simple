# tools/crew/exam/readers

Measures whether a code reader finds planted faults and avoids false findings on untouched changes.

It reuses the row format (`exam-run 1`), unfinished-run check, unknown-value sums (`-`), and exact sign-test comparison (`compare 1`) from `tools/crew/exam/exam.py`.

```
python3 -I -B tools/crew/exam/readers/readers.py digest TASKS
python3 -I -B tools/crew/exam/readers/readers.py plant REPOSITORY CHANGES CONFIG SEED OUT
python3 -I -B tools/crew/exam/readers/readers.py check REPOSITORY TASKS CONFIG
python3 -I -B tools/crew/exam/readers/readers.py run REPOSITORY TASKS CONFIG ROWS FINDINGS
python3 -I -B tools/crew/exam/readers/readers.py report ROWS FINDINGS
```

CONFIG is the one of `exam.py`. `plant` and `check` need its `work` and use its `link` and `environment`; `run` needs all of it, with `job reader`. For C of this repository write `link gate PATH`, the folder `gate` as the repository pins it.

**Exit codes:** match `exam.py`: 0 done, 1 wrong call, 2 unreadable or wrong input, or a command does not start (also `clang`), 3 invalid task or fault, 4 repository or output file error, 5 agent had no turn (exit 75), 7 another run locks `work`.

## Fault kinds

Five kinds are supported:

- `limit`: a limit off by one (`<` / `<=`, `>` / `>=`, or Python slice `[:name]` changed to `[:name + 1]`).
- `owner`: a missing owner check (a guard that compares `owner`, `actor`, `caller`, `user_id`, `account` or `user` with `!=` is disabled; a comparison with nothing, such as `owner != NULL`, is no such guard).
- `crash_order`: a wrong order at a crash (adjacent write/flush/save line swapped with a state/mark/clear line that does not use its result).
- `dead_test`: a test that cannot fail (an `assert`, `self.assert...` or a one-line `CHECK...` of `gate/ctest` weakened to always hold; proven by a hidden meta-test that runs the changed test against a known-wrong implementation).
- `overflow`: a missing overflow guard (pre-check before addition or multiplication disabled).

## Planting (`plant`)

Reads `*.change` files below `CHANGES` in name order (1 to 999 files) and writes one `NAME.task` for each into `OUT`. An `OUT` that holds tasks already is refused.

- The clean code of every change must pass all its named tests. If not: `skip 1 change=NAME reason=clean tests failed`.
- Every third change (positions 3, 6, 9, ...) is left untouched (`planted 0`, `kind none`).
- Each other change gets at most one fault. The same `SEED` selects the same sites in the same order.
- A fault is accepted only if its lines fit the `.task` limits, the program differs (syntax tree for Python; tokens without comments for C), the file still compiles, and a named hidden test turns red.
- C is compiled inside the prepared copy with `clang -fsyntax-only`, `-I.`, `-Igate`, and each `-I...` and `-D...` that stands in `run`. A C file that does not even compile unchanged gets no fault; when that holds for all files with a site: `reason=clean code does not compile`. Without `clang` nothing is guessed: `plant` and `check` end with 2 and `clang does not start`.
- If no fault fits: `reason=no fitting fault site`. Nothing is planted by force. Files that are links or not UTF-8 are passed over.

**Red** is a test only when its own status says so, whatever the exit code is: a `gate/ctest` line with `"status":"fail"`, a line of `unittest -v` or its heading `FAIL: NAME`, or `FAIL`, `FAILED`, `ERROR`, `not ok` directly in front of or behind the name. A skipped test is not red, whatever its reason says. A test that never ran, because the program did not start or was stopped, is not red either.

## Change format (`NAME.change`)

Lines `WORD VALUE`, then a line `words` and brief text for the reader. The text must not name the commit.

| Word | Count | Value |
|---|---|---|
| `commit` | 1 | 40 hex digits |
| `file` | 1 to 8 | file or directory paths shown to the reader and searched for fault sites (`plant` expands directories to sorted non-hidden blob files) |
| `hidden` | 1 to 16 | hidden test files or folders (never given to the reader) |
| `run` | 1 | test command run from copy root |
| `pass` | 1 to 32 | named tests that must pass on clean code |
| `minutes` | 1 | 1 to 999 |
| `why` | 1 | short description |

## Task format (`NAME.task`)

Output of `plant` (and template format in `starter/faults/`). Same header style as `.change`, plus:

| Word | Count | Value |
|---|---|---|
| `planted` | 1 | `0` (untouched) or `1` (planted fault) |
| `kind` | 1 | `none` when `planted 0`, else one of the five kinds |
| `target` | 0 or 1 | planted file within `file` and not within `hidden` (required iff `planted 1`; folders and links are refused by `check`) |
| `line` | 0 or 1 | 1-based line of the planted fault (required iff `planted 1`) |
| `old` | 0 to 8 | original line or adjacent lines (required iff `planted 1`, stands once in `target`) |
| `new` | 0 to 8 | replacement line or lines (required iff `planted 1`, differs from `old`) |
| `harm` | 0 or 1 | one-sentence reason for the harm (required iff `planted 1`) |
| `proof` | 0 or 1 | named hidden test that turned red (required iff `planted 1`) |

## Agent findings form

The agent command in `CONFIG` receives `{brief}`, `{folder}`, `{use}`, and `{findings}`. The brief holds the text of the arm, the words of the task, the path of the findings file and the form below with its limits: 200 lines, paths from the root of the copy, one line number, 300 characters.

`{findings}` must be a regular file (never a symlink or FIFO) of at most 512 KiB containing either:

- `none` (alone, when the reader reports no faults), or
- 1 to 200 lines of `finding <file> <line> <what>` (`<file>` from the root of the copy, without `/` or `./` in front and without `..`, `<line>` positive integer 1 to 999999, `<what>` 1 to 300 characters, not only blanks).

On a **planted** change, a finding matches if `<file>` equals `target` and `abs(line - planted_line) <= 5`. It sets `right=1` and `found=1`; every non-matching finding counts as `false`.

On an **untouched** change, every finding counts as `false`. `right=1` only when there are zero findings.

If the agent exits non-zero or times out, or if `{findings}` is missing, empty, malformed, too large, a symlink, or a FIFO, nobody knows what the reader found. The row says `right=0`, `false=-`, `found=-`, `findings=-`, `end=failed` (or `stopped`), and sums that include `-` print `-`.

## Starter faults (`starter/`)

Contains twelve self-contained invented changes (`starter/changes/`) with hidden tests (`starter/hidden/`) and fault definitions (`starter/faults/`):

- 3 `limit`: `limit-slice`, `limit-slots`, `limit-page`
- 3 `owner`: `owner-delete`, `owner-read`, `owner-rename`
- 2 `crash_order`: `crash-wal`, `crash-checkpoint`
- 2 `dead_test`: `dead-test-sum`, `dead-test-bound`
- 2 `overflow`: `overflow-add`, `overflow-mul`

These are invented fixtures, not commits from Simple's git history. `tests/test_readers.py` commits them into a temporary repository and runs `readers.py check` to prove every single fault turns its named hidden test red while clean code passes.

## Rows and report

`ROWS` contains only `exam-run 1 ...` lines, so `exam.py report ROWS` reads it directly. `FINDINGS` holds one matching `reader-run 1 ...` line per run with `planted`, `kind`, `found`, `false`, and `findings`.

`run` writes the finding first and its row after it. Started again it does only what is missing. When it was stopped between the two, the one finding too many at the end, or a last line that is only half written, is taken away and that run is done again. Any other difference between the files is refused, and both stay as they are. ROWS and FINDINGS must be two files.

`report` checks that `ROWS` and `FINDINGS` match by run key, calls `exam.report`, and then prints:

- `reader-kind 1 ... arm=.. kind=.. found=.. total=..` for each planted kind.
- `reader-summary 1 ... arm=.. found=.. planted=.. untouched=.. false=.. changes=.. false-per-change=.. price-per-found=..`

`false-per-change` is `-` when any run has unknown `false` (`-`). `price-per-found` is in millionths of a US dollar and is rounded to the nearest whole number, half up. It is `-` when a price or a `found` is unknown, or when zero faults were found.

## Limits and what this does NOT do

- Limits: 1 to 999 changes/tasks, 1 to 200 findings per change, line numbers 1 to 999999, `what` text 1 to 300 characters, `LINE_SLACK = 5`, `UNTOUCHED_EVERY = 3`.
- Starts no model by itself: `run` starts the command of CONFIG. Tests use `tests/scripted_reader.py`.
- Does not include tasks for critics of designs.
- Does not sandbox the agent or the test command. Like `exam.py`, the caller must run them inside a box.
- Does not touch `tools/crew/exam/exam.py` or any file outside `tools/crew/exam/readers/`.
- Automatic fault planting uses fixed AST/line/token patterns for Python and C; it does not use an LLM and skips changes where no pattern yields a proven failing test. In the C of this repository nearly all sites are `limit` or `dead_test`; sites of the other three kinds are rare.
- Every try at a fault writes a whole copy of the commit, so `plant` on a large repository takes time and disk writes.

## Tests

```
python3 -I -B tools/crew/exam/readers/tests/test_readers.py -v
```

The tests of C need `clang`; without it they are skipped.
