Which checks caught something, which cried wolf, and what they cost: figures out of the lines of tools/checkrows.

```
python3 -I -B tools/lake/checks/checks.py LAKE COMMAND
```

`LAKE` is a folder of its own outside every repository (mode `0700`). DuckDB 2.0.1 comes through `uv`, offline (`LAKE_UV` names another `uv`).

| Command | Does |
|---|---|
| `import FILE...` | takes day files `YYYY-MM-DD.tsv` of `tools/checkrows` in; one line for each |
| `report [--days N]` | four tables over the last `N` days that the lake holds (default 30; 1 to 99999) |
| `counts --project NAME --list FILE` | prints totals the book does not have yet; changes nothing |
| `counts --project NAME --list FILE --taken FILE` | keeps the lines the book accepted (path, never text); prints nothing |
| `missed --project NAME` | prints slips not taken yet |
| `missed --project NAME --taken FILE` | keeps the slip lines the book accepted; prints nothing |

`--list` is what `tools/checks/known.py list --versions FILE` printed and the book took last.

| Exit | Meaning |
|---|---|
| 0 | done |
| 1 | usage |
| 2 | list, kept/taken file or `lost` is wrong or unreadable; nothing is kept |
| 3 | no lake, nothing stored yet, or folder mode is not `0700` |
| 4 | a day file was refused and named; no part of it is stored, other files are |
| 5 | less than 10 GB free |
| 6 | DuckDB does not start through `uv`, offline, or a file cannot be written |
| 7 | another run holds the lake |

## Lake folder

`runs/YYYY-MM/runs-YYYYMMDD.parquet` (sorted by check), `questions/YYYY-MM/questions-YYYYMMDD.parquet`, `taken/figures-XXXXXXXXXXXXXXXX.tsv` (first 16 SHA-256 hex digits of project name), `taken/slips.tsv`, `lost` (optional integer added to `series` 1), `lock`, `work`, `spill`.

## What came of a red

Only `red` and `green` of one check in one run (same project) count, ordered by `(time, number)`; trials of old code are excluded. A question with run `-` is its own run. An episode starts with a red when the prior line is not red or is more than 24 h older. A cause is one finding key in one episode, ending at the first green up to 24 h after the last red. Changes across all non-trial questions of that run after the first red and up to that green decide:

| In this order | Counts as |
|---|---|
| `product` among them | catch |
| `-` among them | no known end |
| `test`, `check or policy` or `exception` | false alarm |
| nothing but `nothing` | unsteady |
| only `build file` or `other` | no known end |

Without a green: `given up` when the newest stored question of the lake is more than 24 h after the last red, else still open. The clock is never read. Causes belong to the version, corner and local day of their first red on `edit` or `after landing`.

## Output lines

- `counts` (18 tab-separated fields, `edit` and `after landing` only, sorted by check u64 little-endian then corner, max 1 MiB): `check`, `version`, `cpu_ms`, `wait_ms`, `runs`, `reds`, `catches`, `false_alarms`, `unsteady`, `given_up`, `left_out`, `not_run`, `wait_timed`, `cpu_timed`, `began`, `last`, `corner`, `series`. Standard error: `counts`, printed, waiting, series, first day, last day.
- `missed` (7 tab-separated fields, sorted by check u64 little-endian then red tree, each pair once): `check`, `version` (16 zeros if unknown), red `tree` (64 hex), `3`, `corner` (0 if unknown), local `day`, `1`. Standard error: `missed`, printed, waiting.

## Reports

Each table prints `# NAME`, column names, then rows (`-` for empty):

| Table | Columns |
|---|---|
| `checks` | `project name corner runs reds catches false_alarms unsteady given_up no_end left_out not_run cpu_s wait_s share at_most` |
| `days` | `day questions runs reds catches false_alarms unsteady given_up cpu_s wait_s` |
| `late` | `project name on_edit before_good after_landing slips` |
| `dear` | `project name catches wait_s wait_s_each` |

## Notes

- It decides nothing. The figures stand in the log only once a day; the slips do not wait.
- Order of a day: `import`, `counts`, hand it in, and **only after the book answered "taken" or "the same"** `counts --taken`. A refused text comes again.
- Whoever writes the lines must name the project (`checkrows block --project`): a question without one is in no total for the book, and `counts` says how many there are. `report` shows them under the project `-`.
- Only `import` changes the tables. A day that comes late is imported like any other.
- **A day file with half a block at its end** (stopped writer) is refused at each import with the whole day. On the running day the next `checkrows block --append` repairs it. Once that day is over in UTC and no writer is at work: keep a copy, cut away everything behind the last whole line starting with `end`, and import again. Only the half block is lost; without a whole `end` line there is nothing to import.
- Ends of reds may move with a late day. Runs and times never fall; when lines are lost for good, write a higher number into `LAKE/lost`.
- `at_most` is only for checks without a red; `lib/ds/checkfigures` does the others.
- The rows name edits, runs and models: keep the lake outside every repository.

## Measured

All rows are invented: 4,300 checks, 15 days, 300 runs, 50 checks in each question. The times are from a shared machine, with the 4 GB of memory that the program allows DuckDB.

| 10 million rows | `import`, all days | `counts` | `missed` | `report` |
|---|---|---|---|---|
| 1 % red, 30 % left out, the rest green | 68.5 s | 3.5 s | 1.5 s | 10.3 s |
| 10 % red, 10 % left out, the rest green | 77.8 s | 24.3 s | 5.3 s | 84.1 s |

- A day file had 108 to 112 MB, the Parquet files of all days 95 to 102 MB.
- What came of a red is read only out of the lines of checks that were red in the same run (view `red_stories`). So the share of reds decides the time. The view joins with `DISTINCT` names and not with `SEMI JOIN`: from about 5 million rows DuckDB turned that one round, held every line in memory and stopped at the limit.
- `counts` prints about 88 bytes a line: 377,521 bytes for 4,300 checks after one day with 200,000 rows. At 10 million rows it was 100 bytes a line. No real day was measured yet.

## Tests

The CI does not run them: `python3 -B tools/lake/checks/tests/test_check_ends.py -v` (same for `counts`, `files`, `slips`, `report`, and `many`: 6 million rows with 80 MB of memory, some seconds).
