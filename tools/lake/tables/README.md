# tools/lake/tables

What agents ran, what the build queue did and what Buck2 built, as Parquet: one file per table and UTC day, to be asked with SQL also
after weeks.

```
gate/tools/buck2 build //tools/lake/command/kind:command-kind --target-platforms toolchains//:linux_release --show-full-output
python3 -I -B tools/lake/tables/lake.py CONFIG copy [--every SECONDS]
python3 -I -B tools/lake/tables/lake.py CONFIG import [--dry]
python3 -I -B tools/lake/tables/lake.py CONFIG ask FILE.sql
```

DuckDB is `duckdb==2.0.1`, started through `uv run --offline`: the package must already be in the cache of `uv`. `LAKE_UV` names
the `uv` program, `UV_CACHE_DIR` its cache. `copy` and `--dry` need no DuckDB. The event log of a production system has its own lake
(`../parquet`) and never enters this one.

## Configuration

A private text file outside the repository. Blank lines and lines that begin with `#` are left out. A `DIR` or `FILE` is a whole path or
begins with `~`; it may hold spaces, but not `*`, `?` or `[`.

| Line | What |
|---|---|
| `lake DIR` | the folder of the lake, made with mode 0700; another mode is refused |
| `free GB` | an import or a copy starts only when so much space is free |
| `most GB` | the largest size of the whole lake; 40 without this line |
| `machine NAME` | the label for the column `machine`; without it the column is empty |
| `state DIR` | the `state` folder of `../command/watch`, for the table `commands` |
| `jobs FILE` | the log of the build queue, for the table `jobs` |
| `programs DIR` | the folder of the built `command-kind`; needed for `jobs` |
| `pass NAME` | a program that only starts another one, see `../command/kind`; at most 16 |
| `front TEXT` | a word that the queue writes in front of a command, for example `quick:`; at most 16 |
| `again TEXT` | such a word that says: this job did not count, the same one runs again; at most one |
| `cut LENGTH` | the log cuts commands, with the word in front, at so many characters |
| `answers DIR` | the folder `parquet` of `../usage/command`, for the view `answers` |
| `buck2 PROGRAM DIR [DIR...]` | Buck2, and folders with output folders below, for `builds` and `actions`; a path with spaces stands in quotes |
| `raw-days DAYS` | so long the copied logs stay; 90 without this line |

## Tables

`LAKE/<table>/<yyyy-mm>/<table>-<yyyymmdd>.parquet`. Every table begins with the columns `machine`, `run`, `ticket` and `time`. Times are
UTC. **What is not known is empty, never guessed:** no source names a run or a ticket, so these two are empty now.

| Table | Columns after the four | From |
|---|---|---|
| `commands` | `id`, `session`, `agent`, `kind`, `background`, `ended`, `state`, `exit`, `answer_size` | the row files of the watch; `time` is the start |
| `jobs` | `started`, `ended`, `exit`, `slot`, `lane`, `place`, `again`, `cut`, `kind` | the log of the queue; `time` is when the job was asked for |
| `builds` | `build`, `duration_us`, `command`, `success`, `actions`, `failed_actions` | the logs of Buck2; `time` is the start |
| `actions` | `build`, `duration_us`, `ran_us`, `category`, `target`, `kind`, `exit`, `output_size`, `memory` | the same; tests of this gate are actions |

- `state` is `ended`, `stopped`, `gone` or `open`. A real end wins over a stop, a stop over `gone`. A gone command has no `ended`.
- `exit` of a command is a text: a number, or `error` when it never ran (`../command/read`). `answer_size` counts letters and digits.
- A command lies in the file of its start day, also when it ends days later.
- The log of the queue has tabs and 9 columns or more: asked, started, ended (`2026-01-02T03:04:05Z`), exit code, two that are not used,
  slot, lane, command. Other lines are counted and left out.
- **The text of a command is never stored**, only its kind. `place` is the word that stood in front of it.
- **The kind of a job can be wrong.** The log has lost the quotes of the command, so quoted text is read as commands. Where `cut` is
  true the end may be missing too.
- `command` is the word after `buck2`: `build`, `test`, `query`... `success` is false when the build was not completed, the command ended
  with an error or a test failed, and empty when the log has no result. The field `is_success` of the logs is not used: it is always false.
- `duration_us` of an action is the time from its start to its end as Buck2 sees it, and **holds the waiting for a free place**. `ran_us` is
  the time without it: use this one to compare compilers and tests.
- `kind` of an action says how it ran: `local`, `remote`, `simple` (Buck2 itself wrote the file), a cache... `exit` is that of its last
  command and empty when it had none. `memory` is in bytes and empty when the log does not state it.
- Command lines, environment, output and folder names are in no table. **The raw copies do hold command lines and output**; so the lake
  has mode 0700.

## Copies of the logs

A Buck2 output folder keeps only its last logs, and some folders are deleted right after the job. So `copy --every 60` is a small loop
of its own; an import may work beside it.

- It looks for `log/*_events.pb.zst` in the folders of the configuration, with the folder `log` at most 6 levels below. Links are not
  followed, and nothing is searched below an output folder that has logs.
- A log is copied to `LAKE/raw/<yyyy-mm>/` under its own name, once per build id, when it holds the end of the command. An unfinished one
  is looked at again only when its size changed; a single `copy` does not remember the sizes.
- A log that this Buck2 cannot read is copied too, and said on standard error: Buck2 itself may be at fault, for example when it was
  killed. **A log that is larger than its copy is copied again**, so nothing is lost when Buck2 works again. A single `copy` then also
  asks for `PROGRAM --version` and ends with code 6 when that fails; `--every` goes on. A program that cannot be started ends both.
- A log that may not be read where it lies is passed over and counted, and the others go on. A single `copy` then ends with code 4.
- A log that is only cut off waits like an unfinished one, also when it holds the end: Buck2 writes a log on for a
  moment after its command has ended.
- The import reads the copies with `PROGRAM log show FILE` through a pipe. Each log is read once. One that cannot be read is counted,
  noted in `unreadable.tsv` and read again only when `PROGRAM --version` says something else or a larger copy took its place.
- **Builds whose folder was deleted before the next copy have no log. The complete list is the table `jobs`.** Each import prints both
  numbers for the last 14 days: jobs whose kind names `buck2`, and builds with a log.
- Each import removes copies older than `raw-days`: only regular files directly in `LAKE/raw/<yyyy-mm>/` whose names have exactly the
  form of a log; the age comes from the name. `import --dry` only prints what would go.
- When the lake holds `most` or more, copy and import stop with code 5. Tables are never deleted.

## One import

- `commands` and `jobs`: the last 14 days, made anew from what the sources say, so these must still hold 14 days. Older files are never
  touched: a command that ends after more than 14 days stays `open`.
- `builds` and `actions`: every copy that is not in the tables yet is added to the files of its days.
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
| 5 | too little space is free, or the lake is as large as it may be; nothing is added |
| 6 | DuckDB, `command-kind` or Buck2 did not run, a table is damaged, or a file cannot be written |
| 7 | another import, or another copy, is at work; nothing is changed |

## Tests

CI does not run them. From the repository root, with the built program:

```
export LAKE_PROGRAMS=PROGRAM_DIRECTORY BUCK2_PROGRAM=BUCK2
uv run --offline --no-project --with duckdb==2.0.1 python -I -B tools/lake/tables/tests/test_tables.py -v
uv run --offline --no-project --with duckdb==2.0.1 python -I -B tools/lake/tables/tests/test_builds.py -v
```

Without `BUCK2_PROGRAM` the test that builds an invented project is skipped.
