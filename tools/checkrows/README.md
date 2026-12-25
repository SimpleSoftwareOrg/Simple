# checkrows

One line for each run of a check, from the files our tools write; the lines stay when the files are deleted.

Nothing calls this program yet. Standard library only (Python 3.12).

## Commands

`python3 -I -B tools/checkrows/checkrows.py [--root DIR]` followed by one of:

| Command | Does |
|---|---|
| `version [--gate FILE] NAME...` | Prints `NAME<tab><64 hex>` per check; exit 2 and nothing printed if any name has no version |
| `block RUNS [--WORD VALUE]... [--append DIR]` | Prints one block, or appends it to `DIR/YYYY-MM-DD.tsv` (UTC day of `--time`) |
| `read FILE...` | Reports `FILE: N blocks, M checks`, or the first bad line `FILE:LINE: reason` |

Exit 0: done and complete. Exit 1: written but not complete, or `read` found a bad line. Exit 2: bad call, unreadable input, or a file of the day that cannot be written; no block is written.

## RUNS

Six tab-separated fields: kind, name, file, processor ms, waiting ms, why (`always`, `trial`, `drawn`, `asked`).

| Kind | Name | File |
|---|---|---|
| `test` | target without `//` | `results.jsonl` |
| `random` | target without `//` | `verdict` |
| `house` | `-` | combined stdout and stderr of `tools/wave5-check.sh` (gives 7 lines) |
| `gate` | comma-separated packages, or `-` | gate quick-run JSONL (times come from the file, so `-` here) |
| `left out`, `did not build` | any check | not read |

The same name appearing twice (for example release and sanitizer) merges into one check: times add (one `-` makes the sum `-`), the worst verdict wins, and `why` must match.

## Form

First line: `checkrows<tab>1`. Then blocks of `question`, sorted `check` lines, and `end<tab>COUNT<tab>complete|not complete`.
**R1:** `complete` means `required = COUNT + stored`; `required` of `-` is never complete.
The form lasts. A new field makes it `checkrows 2`; `read` of today refuses that.

| `question` field | Allowed |
|---|---|
| `tree`, `question`, `judge` | `-` or 64 lowercase hex digits |
| `edit`, `run`, `item`, `project`, `model` | 1-200 printable characters |
| `required`, `stored` | `-` or digits (`stored`: digits) |
| `place` | `-`, `edit`, `before good`, `after landing`, `trial of old code` |
| `changed` | `-`, `nothing`, or comma-separated `product`, `test`, `build file`, `check or policy`, `exception`, `other` |
| `time` | ms since 1970, up to 14 digits |
| `drawn` | `-` or drawn number (filled by another tool) |

| `check` field | Allowed |
|---|---|
| `name` | target, or `check:[a-z0-9-]+`, max 160 bytes, unique in a block |
| `version`, `key` | `-` or 64 lowercase hex digits |
| `cpu_ms`, `wait_ms` | `-` or up to 18 digits |
| `corner` | number from `tools/checks/corners.tsv` for the first two parts of the package; `1`, the whole tree, if they are not in it, for a house rule and for more than one package; `-` without that file |
| `findings` | count; `> 0` iff `said` is `red` |
| `said` | `red`, `did not build`, `machine failed`, `left out`, `green`, `nothing to judge` |
| `why` | `always`, `trial`, `drawn`, `asked` |

Finding key: SHA-256 of `rule<tab>module<tab>file<tab>function` (no line number). Block `key`: SHA-256 of sorted distinct finding keys, each followed by newline.
A time `-` is not known. Such a run counts among the runs, not among those with a known time.

## Check version

- Test or random-input target: SHA-256 of `test 1`, canonical JSON of its `c_test`/`c_fuzz` rule (lists and `+` resolved), and sorted `path<tab>sha256` for its `srcs` and every `*.h` directly in a `tests` folder holding one of them. Product code and BUCK formatting do not change it.
- A kit file `tests/x_kit.c` counts for a test only when it stands in its `srcs`. When it is a library of its own, a change of it does not change the version.
- House rule (`check:STEM-...`): SHA-256 of `house 1` and sorted `tools/FILE<tab>sha256` for `tools/STEM.py` or `.sh` and scripts beside it that it imports.
- Gate check (listed in `gate/gate/order.txt`): taken from `--gate FILE`; missing gives exit 2.

## Reading outputs (R15)

Results come from files, never from exit codes. A missing file counts as an empty one: `machine failed` for `test`, `random` and all seven house rules; a `gate` file gives no lines, a note on standard error and exit 1.

- `results.jsonl`: counts only when every line is a JSON object, there is at least one case, the ids are unique, every case is `fail` or `pass` with `asserts >= 1`, and the summary at the end fits. Then one `fail` gives red and none gives green. Everything else (including `{"probe":"unavailable",...}`) gives `machine failed`.
- `verdict`: `pass` gives green; `fail rc=N` gives red; anything else gives `machine failed`.
- `wave5-check`: counts only when the last line of the whole script is there and fits the number of rules that failed; otherwise all seven are `machine failed`. Then a rule is red when its summary count, its findings and `exited 1` agree, green with 0 findings and no exit line, `nothing to judge` when it says so, and `machine failed` in every other case. Credited `debtcheck` lines cancel their uncredited match; `application '...'` and `array-typedef` lines are notes.
- Gate JSONL: `red` needs keys; `green` and `nothing` (`nothing to judge`) forbid them; everything else, `did_not_run` too, gives `machine failed`. One unreadable line, or a check that stands twice, drops all gate lines and exits 1.

Appending holds `flock`, strips any trailing incomplete block, and writes the whole block in one call (reverting on `OSError`).
The lines name edits, runs and models: keep them outside of every repository.

## Tests

```sh
python3 -I -B -m unittest discover -s tools/checkrows/tests -t tools/checkrows/tests
```
