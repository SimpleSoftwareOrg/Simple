# tools/lake/work

From one agent, one run or one request to everything that belongs to it. It reads the lake of `../tables` and three lists, and writes only to its output. Names and kinds only, never the content of a command.

```
python3 -I -B tools/lake/work/work.py CONFIG session|run|ticket NAME
python3 -I -B tools/lake/work/check.py CONFIG
```

DuckDB is `duckdb==2.0.1`, started through `uv run --offline`. `LAKE_UV` names the `uv` program, `UV_CACHE_DIR` its cache.

## Configuration and lists

One `word path` in a line; `#` begins a comment. A word twice or unknown, or no `lake`, stops with code 2. A list word omitted from CONFIG is a hole, `no-list`, and no error; a configured list file that is missing or cannot be read stops with code 4.

| Word | Meaning |
|---|---|
| `lake FILE` | needed: the configuration of `../tables` (its words `lake`, `answers`, `state`) |
| `runs FILE` | the ledger of runs as a list |
| `branches FILE` | which session worked on which branch |
| `tokens FILE` | `tokens.tsv` of `tools/lake/usage/report` |

| List | First line (tabs) | A line |
|---|---|---|
| `runs` | `run ticket parent origin sessions pull started_ms ended_ms outcome` | `run` 1 to 20 digits without a leading 0; `ticket` is `project-number`; `origin` is `window` or `tool`; `sessions` up to 16 with commas; times in ms, at most 14 digits; all but `run` may be empty |
| `branches` | `project branch session` | only `agent/<issue>-<run>-<8 hex digits>`, the name that the factory gives, says a run and a ticket. Any other name is counted in `branches-of-no-run`. Nothing is guessed |
| `tokens` | none | 12 columns, as `usage-report` writes them |

A list is refused whole (code 4) when it cannot be read, begins with another first line, the last line has no end, or it is larger than 64 MiB; and with the number of the line when a line is damaged, a run stands there twice, a run goes on from itself, a run ends before it begins, a token key stands there twice, or a token number is larger than 64 bits.

| Exit code | Meaning |
|---|---|
| 0 | done |
| 1 | wrong call |
| 2 | wrong configuration |
| 3 | there is no lake |
| 4 | a list cannot be read, is damaged, is cut off, or is larger than 64 MiB |
| 6 | DuckDB does not start or a table cannot be read |
| 8 | `work.py`: nothing under this name (the rest is still printed). `check.py`: a table is red or an exception is needless |

## Output

For `ticket amber-12` in an invented lake (tabs between columns; empty trailing cells omitted here):

```
time	what	run	session	agent	name	state	took_ms	answers	fresh	cache_read	write_5m	write_1h	out_text	out_think
2026-01-19T12:00:00Z	ticket	without a run			amber-12	open
2026-01-20T08:00:00Z	run	41			new	failed	600000
2026-01-20T08:01:00Z	command	41	s1		make	0	30000
2026-01-20T08:02:00Z	tokens	41	s1		opal-1	birch		1	1	2			3
2026-01-20T09:00:00Z	run	42			new	published	600000
2026-01-20T09:01:00Z	command	42	s2		buck2 build	2	5000
2026-01-20T09:01:40Z	alarm	42	s2		stuck buck2 build	closed	25000
2026-01-20T09:02:00Z	command	42	s2	a1	git log	0	7000
2026-01-20T09:02:10Z	call	42			grep	1	120
2026-01-20T09:02:30Z	tokens	42	s2	a1	opal-1	birch		1	4				1
2026-01-20T09:02:40Z	call	42			cat	stopped
2026-01-20T09:03:00Z	job	42			buck2 build	0	60000
2026-01-20T09:03:10Z	build	42			test	good	60000
2026-01-20T09:03:20Z	test	42			root//lib:one	1	2500
2026-01-20T09:06:00Z	tokens	42	s2		opal-1	birch		2	10	12			6	3
2026-01-20T10:00:00Z	run	43			goes on from 42	open
2026-01-20T10:01:00Z	command	43	s3		sleep	open
2026-01-20T11:00:00Z	commit	42			amber@aaaaaaaaaaaa
2026-01-20T12:00:00Z	message	without a run			amber-12-c7
session	s1	1	1	2			3		100	0
session	s2	3	14	12			7	3	600	0
without a run	answer	0	1
without a run	build	0	1
without a run	call	0	1
without a run	command	0	2
without a run	job	0	1
hole	no-table	disks
hole	no-table	folders
hole	branches-of-no-run	1
hole	session-without-answers	s3
hole	steps-not-shown	1
```

`session` lines show the sums for each session, then `list_price` in micro-dollars and `unpriced`, both taken from `tokens`. `without a run` lines show the kind, how many of them are in this trail, and how many there are in the whole lake (including those of this trail).

## The seven records

Each view in `keys.sql` begins with `machine`, `run`, `ticket`, `time`, `goal`, `origin`. `goal` is empty everywhere today.

| View | Source |
|---|---|
| `machine_records` | `disks`, `folders` |
| `account_records` | `answers` (grouped by account and session) |
| `run_records` | `runs` |
| `build_records` | `jobs`, `builds` |
| `action_records` | `commands`, `toolcalls`, `actions` |
| `use_records` | `answers` |
| `alarm_records` | `alarms.tsv` in `state` of the `../tables` configuration |

`things` (`ticket`, `review`, `message`) and `commits` appear in the trail as results. Values that a table already has win over `belongs`. A session gets a run or ticket only when exactly one is known for it. A commit that names two tickets stands once in the trail of its run. It gets its run through `pull`, from the one run in `runs` with that pull request and a ticket of the same project. With two or more such runs the commit stays without a run, and the hole `pulls-of-two-runs` counts these pull requests in the whole lake. A commit that names no ticket gets the ticket of the runs of its pull request, when only one is known for them.

## Borders

| Border | What happens |
|---|---|
| a time of an answer from 253402300800000 ms on (year 10000) | the time is empty, the line stands last, its tokens count |
| tokens of a kind that no answer reports | empty, never 0 |
| sums | `HUGEINT` in DuckDB, no overflow with `UBIGINT` values |
| a command still open | `state` is `open`, `took_ms` is empty |
| duration of a build | whole milliseconds, cut: 2500999 µs is 2500 |
| a call of `toolcalls` | at `began`, or at `time` when `began` is empty; `state` is the exit code when it ended, else the word of the table |
| tokens | come only from `answers`, never also from the ledger, so nothing is counted twice |
| Buck2 actions that are no tests (`ctest_results` and `fuzz_run` are tests) | not listed; `steps-not-shown` counts those of this trail, and those without a run and a ticket are not counted at all |

## Checking table keys

`check.py CONFIG` checks that every Parquet file of every table starts with `machine` (`VARCHAR`), `run` (`VARCHAR`), `ticket` (`VARCHAR`), `time` (`TIMESTAMP`) in that order. The folders `raw` and `work` are not tables. A new table without the four columns turns it red. Give it the columns, or write it into `without_keys.tsv` with the reason. An exception that is no longer needed is reported as `needless` with code 8.

**What it cannot know.** No table says which session worked in which run. It comes from the lists `runs` and `branches`. Jobs, builds, tests and the calls of `toolcalls` name no session: as long as their rows have no run and no ticket, they stand in no trail and are only counted under `without a run`. Buck2 actions that are no tests are not listed; `steps-not-shown` counts those of this trail, and those without a run and a ticket are not counted at all. The files call the time `time`; the issue calls it `at`. `goal` is empty everywhere. A session in two runs is not divided. A commit that has neither a run nor a ticket stands in no trail and is not counted. List prices are no bill.

## Tests

```
python3 -I -B tools/lake/work/tests/test_work.py -v
python3 -I -B tools/lake/work/tests/test_check.py -v
```
