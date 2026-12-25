# tools/lake/searchuse

Says for each week how often agents searched the old texts and how often they found nothing, and by a rule whether the search stays.

```
python3 -I -B tools/lake/searchuse/searchuse.py CONFIG [--today DAY]
```

`DAY` has the form `2026-02-18`; without it, today in UTC is used. DuckDB (`duckdb==2.0.1`) comes through `uv`, offline, as in `../tables`; `LAKE_UV` names another `uv`.

## Configuration

A private text file outside the repository. Blank lines and lines beginning with `#` are left out. An unknown word, a wrong value, or a line too many ends the program with its line number.

```
lake ~/invented/lake.conf
start 2026-01-05
leave night-run
```

| Line | What |
|---|---|
| `lake FILE` | once, needed: the configuration of `../tables`; a whole path or one beginning with `~` |
| `start DAY` | once, needed: the first day agents could search, years `2000` to `2999` |
| `least NUMBER` | searches a week, `1` to `9999`; `20` without this line |
| `days NUMBER` | days after `start` that are `too early`, `1` to `9999`; `30` without this line |
| `leave SESSION` | a session that does not count (tests, nightly run), at most 256 lines; `[A-Za-z0-9_-]{1,64}` |

## Output and exit codes

One line with the word, then a tab-separated table with a header line, oldest week first.

| Exit | Standard output |
|---|---|
| 0 | `go` or `too early`, then the table |
| 1 | `stop`, then the table |
| 2 | `cannot tell`, then the table |
| 3, 4, 5, 6 | nothing: wrong call; wrong configuration; lake cannot be read; DuckDB did not start or program fault |

**The word decides, not the code.** Python itself can exit with 1 before `main`, and `uv` uses codes of its own. Read the first line; no word means no answer.

| Column | What |
|---|---|
| `week`, `days`, `counted` | Monday (UTC); days with any row (including left-out sessions); `yes` or `no` |
| `searches`, `searching`, `sessions` | searches; sessions that searched; all sessions (once per week) |
| `nothing`, `failed`, `unknown` | searches by exit: `1`, anything else except `0`/empty, or empty (`0` is found) |
| `nothing_percent`, `failed_percent` | share of searches with a known end, one digit, rounded half up; empty if none known |

A search is a row in `commands` whose `kind` holds the whole name `search.py` (`(^|[+:])search[.]py([+]|$)`). A row without a session counts as a search, not as a session. A week without any row has `0`, `no` and eight empty fields, never zeros.

## The rule

Weeks run Monday 00:00 to Sunday 24:00 UTC. Only full weeks beginning on or after `start` and already over (`Monday + 7 days <= today`) are listed. A week counts when at least 5 of its days have any row.

1. `today - start <= days`: `too early` (also before `start`, and also when the table `commands` is missing).
2. Keep the counted weeks among the last 4 full weeks; a missing week is not replaced by an older one. Fewer than 2: `cannot tell`.
3. Sum of searches >= `least * number of counted weeks`: `go`, else `stop`.

The lake is opened on every run, even before the first full week. A missing `commands` table prints a note to standard error and gives `cannot tell` after day `days`.

- **It switches nothing off.** A person or another program acts on the word.
- **Some searches are not counted.** A kind names at most two programs, so a search behind two others is not seen, and two searches in one command are one. Searches through another program than `search.py` are not here.
- **The end is that of the whole command.** `search.py WORDS | head` ends with 0 also when nothing was found, and `search.py WORDS | grep X` ends with 1 also when something was found. When a later command fails, its end is taken for that of the search. So both shares are only near the truth; the rule does not use them.
- Another program that is called `search.py` counts as well: the kind has no folder.
- A command that ended after the last import has an unknown end. Import first, then ask.
- No text of a query is read or stored: the table has none.

## Tests

CI does not run them: `python3 -B tools/lake/searchuse/tests/test_searchuse.py -v`
