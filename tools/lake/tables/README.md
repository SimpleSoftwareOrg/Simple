# tools/lake/tables

What agents ran and what the build queue did, as Parquet: one file per table and UTC day, to be asked with SQL also after weeks.

```
gate/tools/buck2 build //tools/lake/command/kind:command-kind --target-platforms toolchains//:linux_release --show-full-output
python3 -I -B tools/lake/tables/lake.py CONFIG import
python3 -I -B tools/lake/tables/lake.py CONFIG ask FILE.sql
```

DuckDB is `duckdb==2.0.1`, started through `uv run --offline`: the package must already be in the cache of `uv`. `LAKE_UV` names
the `uv` program, `UV_CACHE_DIR` its cache. The event log of a production system has its own lake (`../parquet`) and never enters this one.

## Configuration

A private text file outside the repository. Blank lines and lines that begin with `#` are left out. A `DIR` or `FILE` is a whole path or
begins with `~`; it may hold spaces, but not `*`, `?` or `[`.

| Line | What |
|---|---|
| `lake DIR` | the folder of the lake, made with mode 0700; another mode is refused |
| `free GB` | an import starts only when so much space is free |
| `machine NAME` | the label for the column `machine`; without it the column is empty |
| `state DIR` | the `state` folder of `../command/watch`, for the table `commands` |
| `jobs FILE` | the log of the build queue, for the table `jobs` |
| `programs DIR` | the folder of the built `command-kind`; needed for `jobs` |
| `pass NAME` | a program that only starts another one, see `../command/kind`; at most 16 |
| `front TEXT` | a word that the queue writes in front of a command, for example `quick:`; at most 16 |
| `again TEXT` | such a word that says: this job did not count, the same one runs again; at most one |
| `cut LENGTH` | the log cuts commands, with the word in front, at so many characters |
| `answers DIR` | the folder `parquet` of `../usage/command`, for the view `answers` |

## Tables

`LAKE/<table>/<yyyy-mm>/<table>-<yyyymmdd>.parquet`. Every table begins with the columns `machine`, `run`, `ticket` and `time`. Times are
UTC. **What is not known is empty, never guessed:** neither source names a run or a ticket, so these two are empty now.

| Table | Columns after the four | From |
|---|---|---|
| `commands` | `id`, `session`, `agent`, `kind`, `background`, `ended`, `state`, `exit`, `answer_size` | the row files of the watch; `time` is the start |
| `jobs` | `started`, `ended`, `exit`, `slot`, `lane`, `place`, `again`, `cut`, `kind` | the log of the queue; `time` is when the job was asked for |

- `state` is `ended`, `stopped`, `gone` or `open`. A real end wins over a stop, a stop over `gone`. A gone command has no `ended`.
- `exit` of a command is a text: a number, or `error` when it never ran (`../command/read`). `answer_size` counts letters and digits.
- A command lies in the file of its start day, also when it ends days later.
- The log of the queue has tabs and 9 columns or more: asked, started, ended (`2026-01-02T03:04:05Z`), exit code, two that are not used,
  slot, lane, command. Other lines are counted and left out.
- **The text of a command is never stored**, only its kind. `place` is the word that stood in front of it.
- **The kind of a job can be wrong.** The log has lost the quotes of the command, so quoted text is read as commands. Where `cut` is
  true the end may be missing too.

## One import

- It works on the last 14 days. Older files are never touched, so a command that ends after more than 14 days stays `open`.
- The sources must still hold these 14 days: a file is made anew from what they say.
- A file is written whole in `LAKE/work`, compared, synced and renamed. One with the same content stays as it is. So a second run changes
  nothing, and a stop at any point is repaired by the next run.
- When `state` or `jobs` cannot be read, the other table is still written.

## Asking

`ask` prints columns with tabs, the names first. Only `SELECT` is allowed, and only files of the lake and of `answers` can be read. The
views of `views.sql` are one per table, `answers`, and `failed_jobs`: jobs with an exit code that do not run again. A view whose files do
not exist is left out.

The slowest kinds of commands in the last week:

```sql
SELECT kind, count(*) AS commands, round(median(epoch_ms(ended) - epoch_ms(time)) / 1000, 1) AS median_s,
    round(max(epoch_ms(ended) - epoch_ms(time)) / 1000, 1) AS longest_s
FROM commands
WHERE ended IS NOT NULL AND exit IS DISTINCT FROM 'error' AND time >= (SELECT max(time) - INTERVAL 7 DAY FROM commands)
GROUP BY kind
ORDER BY median_s DESC
LIMIT 20;
```

Do jobs wait longer than they run?

```sql
SELECT kind, count(*) AS jobs, round(avg(epoch_ms(started) - epoch_ms(time)) / 60000, 1) AS waited_min,
    round(avg(epoch_ms(ended) - epoch_ms(started)) / 60000, 1) AS ran_min
FROM jobs
WHERE NOT again
GROUP BY kind
ORDER BY sum(epoch_ms(started) - epoch_ms(time)) DESC
LIMIT 20;
```

## Exit codes

| Code | Meaning |
|---|---|
| 0 | done |
| 1 | usage, or the query failed or is no `SELECT` |
| 2 | the configuration cannot be read or has a wrong line |
| 3 | the lake folder cannot be used |
| 4 | a source cannot be read; the others are done |
| 5 | too little space is free; nothing is changed |
| 6 | DuckDB or `command-kind` did not run, or a file cannot be written |
| 7 | another import is at work; nothing is changed |

## Tests

CI does not run them. From the repository root, with the built program:

```
LAKE_PROGRAMS=PROGRAM_DIRECTORY uv run --offline --no-project --with duckdb==2.0.1 python -I -B tools/lake/tables/tests/test_tables.py -v
```
