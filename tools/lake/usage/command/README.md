# tools/lake/usage/command

One command that shows how much of each limit window is used, when it resets and when it will be empty at the present pace,
where the tokens went and what they would cost at list prices, and how much of a weekly limit no counted answer explains. It
reads the usage history and the session files that the Claude desktop app keeps, the transcripts of Claude Code, and the event
streams of Antigravity and OpenCode with the database of OpenCode. It needs no network itself; only the program of an `agy-limits` line asks its service.

```
gate/tools/buck2 build //tools/lake/usage/windows:usage-windows //tools/lake/usage/collect:usage-collect \
    //tools/lake/usage/report:usage-report //tools/lake/usage/gap:usage-gaps \
    --target-platforms toolchains//:linux_release --show-full-output
python3 -I -B tools/lake/usage/command/usage.py [--parquet] CONFIG STATE_DIRECTORY PROGRAM_DIRECTORY
```

`PROGRAM_DIRECTORY` is a folder that holds the four built programs. Only Python's standard library is used, and DuckDB for
`--parquet`. Without a line in the configuration that names transcripts, streams or a database only the limits are shown, and
`usage-windows` is enough.

**The history of the app reaches back about 30 days only.** Older samples stay in `limits.tsv`, so the first run should come
soon, and a later one at least every few weeks.

## Configuration

A private text file outside the repository. Blank lines and lines that begin with `#` are left out. An unknown word or a wrong
line stops the script with the line number, before anything is written.

| Line | What |
|---|---|
| `history ACCOUNT FILE` | the usage history of one account; `FILE` may hold spaces and begin with `~` |
| `reset ACCOUNT WINDOW TIME` | a time at which this window did or will reset, in UTC, as `2026-01-02T03:04:05Z` |
| `claude DIRECTORY` | all `*.jsonl` files below it are transcripts of Claude Code |
| `owners ACCOUNT DIRECTORY` | all `local_*.json` files below it are session files of the desktop app of this account |
| `pin ACCOUNT SESSION` | this session belongs to this account, whatever the apps say |
| `agy-stream ACCOUNT DIRECTORY` | the event streams of Antigravity in the `events.jsonl` files below it |
| `opencode-stream ACCOUNT MODEL DIRECTORY` | the event streams of OpenCode in the `events.jsonl` files below it; they name no model, `-` leaves it unknown |
| `opencode-database ACCOUNT FILE` | the database of OpenCode |
| `agy-limits ACCOUNT PROGRAM` | asks this Antigravity program once in each run how much of its limits is used |

Directories, files and programs may hold spaces and begin with `~`. Both kinds of streams may lie in one folder: the first line
of a file tells whose it is, and each `stream` line takes only its own kind. Name the folder in both lines then.

`ACCOUNT` is a label of your own, at most 32 bytes without spaces. The history holds no reset, so a weekly window needs one
`reset` line; whole weeks are added to it. It is read from the configuration at each run and never stored.

```
history amber ~/invented/amber/plan-usage-history.json
history birch ~/invented/birch/plan-usage-history.json
reset amber seven_day 2026-01-02T03:00:00Z
```

prints, in the time zone of the machine:

```
ACCOUNT  WINDOW     USED  RESET                      POINTS/H  EMPTY AT                              STATE          NEWEST
amber    five_hour  30%   -                          10        2026-01-13 20:40 to 2026-01-13 21:22  unknown-reset  2026-01-13 14:00
amber    seven_day  44%   2026-01-16 03:00 inferred  2         2026-01-14 12:24 to 2026-01-15 03:20  empties        2026-01-13 14:00
birch    seven_day  100%  -                          -         -                                     empty          2026-01-13 14:00
```

## What it reads

Of a history file only the time and the shares of each sample: `sd` becomes `seven_day`, `fh` becomes `five_hour`, another
name stays as its own window. The owner of the samples is only compared: a file with samples of two owners is not used,
because their shares would be mixed. A value that is no share is left out and counted.

Of a session file only the two session ids `cliSessionId` and `lastAssistantCliSessionId`. Of a transcript what
`tools/lake/usage/read` names. **No title, folder or text of a message is stored.** A path with a control character or more than
512 bytes is left out and counted.

Of an event stream what `tools/lake/usage/read` names. Files with another name than `events.jsonl` are left out, an
`events.jsonl` with an unknown first line is counted. One that cannot be read is told, and the run ends with 4.

The database of OpenCode is opened for reading only; SQLite may leave its empty helper files `-wal` and `-shm` beside it. From
the messages of the assistant that have ended and have tokens come id, session, end time, model and token numbers, nothing
else; `cost` is not used. A message that is also in a stream is one row, with the model of the database: the streams are listed
with their sizes before the database is read, and what comes later waits for the next run. The first run reads all messages, a
later one those that began since the last good run or in the 2 days before it.

An Antigravity program is called as `PROGRAM usage --json`. Each limit that is not switched off becomes a window under the name
the program gives it, with source `agy`. A program that is missing, gives no answer in 20 seconds or answers in another shape is
told, and the run goes on. **These limits have a forecast only after two runs 30 minutes to 6 hours apart**, because they are only
read when this script runs.

## Whose session

1. A `pin`, as long as it stands in the configuration.
2. The account that `owners.tsv` already names. It stays when the app forgets the session.
3. The first app, in the order of the configuration, that has the session. When another app names it too, a message counts it.

Answers of any other session show as `(no account)`. A refused call says when a window resets, but not whose window it is: it
counts for the account of its session, and is only counted in a message while that is unknown.

## State folder

Made with mode 0700; a folder with another mode is refused. A lock lets one run work at a time.

| File | What |
|---|---|
| `limits.tsv` | every sample ever seen and every refused call with an account, once, in the columns of `usage_limit` (`tools/lake/usage/record`), sorted by account, window and time |
| `windows.tsv` | one line per window, in the columns of `tools/lake/usage/windows` |
| `owners.tsv` | session, account and who said so (`app` or `pin`), sorted by session |
| `answers.tsv` | one line per answer; `usage-collect` adds to it (`tools/lake/usage/collect`) |
| `refusals.tsv` | every refused call, without its account; `limits.tsv` gets its refused calls from here at each run. This script removes the repeats |
| `marks` | how far each transcript was read, so that a later run reads only what is new; may be deleted at any time (`tools/lake/usage/marks`) |
| `exports.tsv` | until when each OpenCode database was read, and how long `answers.tsv` was then; may be deleted at any time |
| `opencode-N.rows` | the messages of one database during a run; removed at its end |
| `tokens.tsv` | sums by day, model, account, session and agent (`tools/lake/usage/report`) |
| `gaps.tsv` | used and not explained points of each weekly window (`tools/lake/usage/gap`) |
| `parquet/DAY.parquet` | with `--parquet`: the answers of one day (UTC) in the columns of `usage_answer`, sorted by time |

All but `answers.tsv` are replaced atomically, `limits.tsv` and `owners.tsv` only when they change. When a program fails, its table stays as it was.
**Keep `answers.tsv`, `limits.tsv`, `refusals.tsv` and `owners.tsv`:** what they come from vanishes: transcripts and history after some
weeks, a session file when the app forgets the session. The other tables are made from these four.

## What it prints

The windows; then tokens and list price of the last 7 days (UTC), all models, all accounts, the 20 largest sessions and the
types of agents, the largest list price first. The numbers are list prices, not what was paid. **Runs of the factory are not in
them** unless their streams lie in a configured folder.

Last, one line per account and weekly window: how many points were used, how many of them while no counted answer of the account
ran, and how many of those at the time of an answer without an account. Two weekly windows of one account are two lines, because
their points are shares of different limits. **The second number is a lower bound:** one small answer explains a large rise, and
use just before a drop is invisible. Possible causes are use on another machine, sessions without an owner (`owners` or `pin`
names it), transcripts that were gone before the first run, a source that could not be read, and runs of the factory whose streams
are not configured. An account with streams of Antigravity is `not-assessed`, because these know only the change time of their file.

## Parquet

`--parquet` runs `usage.sql` with the pinned `duckdb==2.0.1` through `uv run --offline`, so the package must already be in the
cache of `uv`. `LAKE_UV` names the `uv` program, `UV_CACHE_DIR` its cache; without them `uv` decides. When DuckDB does not start,
the script stops before it changes anything.

## Check against the transcripts

`check.sql` counts the ids and the six sums of one day straight from the raw transcripts, without the programs above, and beside
them those of `answers.tsv`. The two lines must be equal for a day that is over. It reads all transcripts.

```
uv run --offline --no-project --with duckdb==2.0.1 python -I -c '
import duckdb, sys
connection = duckdb.connect()
for name, value in zip(("transcripts", "answers", "day"), sys.argv[2:]):
    connection.execute("SET VARIABLE %s = $$%s$$" % (name, value))
print(connection.sql(open(sys.argv[1]).read()))
' tools/lake/usage/command/check.sql "$HOME/invented/projects/**/*.jsonl" STATE_DIRECTORY/answers.tsv 2026-01-02
```

An answer with a doubt (`tools/lake/usage/read`) or an answer whose lines have times on both sides of midnight can make a
difference.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | done |
| 1 | usage |
| 2 | the configuration cannot be read or has a wrong line |
| 3 | the state folder or one of its tables cannot be used; the damaged table is not changed |
| 4 | a history, session folder, transcript, stream, database or `agy-limits` program could not be used; the others are done |
| 5 | `--parquet`, and DuckDB does not start; nothing is changed |
| 6 | a program failed or a file cannot be written |
| 7 | another run is at work; nothing is changed |

## Tests

CI does not run them. From the repository root, with the built programs; without `LAKE_UV` the tests that need DuckDB are
skipped:

```
USAGE_PROGRAMS=PROGRAM_DIRECTORY LAKE_UV=uv python3 -I -B tools/lake/usage/command/tests/test_usage.py -v
```
