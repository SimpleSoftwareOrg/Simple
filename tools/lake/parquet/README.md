# tools/lake/parquet

`lake.sh <lakeprint binary> <raw file> <lake directory>` adds to the lake the rows of the raw file that it does not hold
yet (`plan/wave5/port.md` section 8). `lake.sql` is the one SQL file; the script runs it with a pinned DuckDB
(`duckdb==2.0.1`) through `uv run --offline`, so nothing is downloaded: the package must already be in the uv cache.
`UV_CACHE_DIR` defaults to `/data/simple-cache/lake/uv`; `LAKE_UV` names the `uv` binary (default `uv`).

| Variable | What |
|---|---|
| `LAKE_PYTHON` | a Python that already has that DuckDB, for a timer that shall not depend on a cache; `uv` is then not used |
| `LAKE_MEMORY` | the most DuckDB may hold, such as `1500MB`; the rest goes to disk below `.batch`. Without it DuckDB decides |

## Layout

```
<lake>/marks
<lake>/<system>/<kind>/<yyyy-mm-dd UTC>/part-<first seq>-<last seq>.parquet
```

System and kind are numbers. Each row goes to the day of its own `time_us` (floor division, so a negative time falls
on its day before 1970); rows of unknown time (`INT64_MIN`) go to the day `unknown`. One file per system, kind and day
of a batch, its rows in `seq` order, named by the lowest and highest `seq` in it. Columns: `system` USMALLINT, `kind`
USMALLINT, `seq` UBIGINT, `cause` UBIGINT, `time_us` BIGINT, `received` BOOLEAN, `origin_system` USMALLINT,
`origin_seq` UBIGINT, `payload` BLOB (empty, not null, for an empty payload), `version` USMALLINT (the number of the
version of the system that wrote the record, empty when it is not known; `0` is stored as empty).

**Files from before have no column `version`.** Read them with `read_parquet(..., union_by_name = true)`: then it is
empty for their rows. Without it DuckDB takes the columns of the first file, and the question fails. Empty means not
known and is no version: count it apart.

**What a version number stands for.** Numbers of versions can come round again and count only inside one event file and
for one system. One lake directory holds one raw file (checked by `marks`), so the directory is the file of a row, and
`filename = true` gives it back for each row. The number of a row stands for the last `rt.version` (`kind = 2`) of the
same system with that number before the row, in the same file. This view keeps file, system and number with each row
and adds the digest of the program; the list holds one lake or more:

```sql
CREATE VIEW lake_programs AS
WITH lake_rows AS (
    SELECT *, regexp_replace(filename, '(/[^/]+){4}$', '') AS lake
    FROM read_parquet(
        ['<lake>/*/*/*/*.parquet', '<other lake>/*/*/*/*.parquet'],
        filename = true,
        union_by_name = true
    )
),
lake_versions AS (
    SELECT
        lake,
        system,
        seq,
        lower(hex(payload[1:32])) AS digest,
        TRY_CAST('0x' || hex(payload[34:34]) || hex(payload[33:33]) AS USMALLINT) AS index
    FROM lake_rows
    WHERE kind = 2
)
SELECT
    event_row.lake,
    event_row.system,
    event_row.kind,
    event_row.seq,
    event_row.version,
    (
        SELECT version_row.digest
        FROM lake_versions AS version_row
        WHERE version_row.lake = event_row.lake
          AND version_row.system = event_row.system
          AND version_row.index = event_row.version
          AND version_row.seq < event_row.seq
        ORDER BY version_row.seq DESC
        LIMIT 1
    ) AS version_digest
FROM lake_rows AS event_row;
```

The payload of an `rt.version` starts with `digest` (`u8[32]`) and `index` (`u16`, low byte first): the number it gives
out stands there, and its own column `version` is empty. A row without a known program has an empty `version_digest`.

A question over two files goes over the digest, never over the number: the same number in two files can be two programs,
and one program can have two numbers. How many files and rows each program wrote:

```sql
SELECT version_digest, count(DISTINCT lake) AS lake_count, count(*) AS row_count
FROM lake_programs
GROUP BY version_digest
ORDER BY version_digest;
```

## One run

1. A new lake (missing or empty directory) gets an empty marks file. A lake that holds files but no marks is refused.
2. Recovery: a `.batch` with a `ready` file is finished (step 5); a `.batch` without one is thrown away.
3. `lakeprint` prints into `.batch/printed`; lines starting with a digit are rows, the rest are the new marks. Any
   exit code but 0 throws the batch away and stops the run (code 3), the lake unchanged.
4. DuckDB writes the Parquet files under `.batch/out` (the temporary names) and syncs them; then `.batch/ready`.
5. Every file is renamed into its place in the lake, and only then the marks file is replaced; `.batch` is removed.

The marks have the same form as before, so a lake goes on where it stopped. `lakeprint` and `lake.sql` belong together:
with a `lakeprint` from before, the run stops and the lake stays as it was.

A crash before `ready` repeats the batch: the marks are unchanged, so the same rows print again under the same names.
After `ready` the next run finishes the renames and the marks, so nothing is lost or written twice.

## Merging closed days

`merge.py <lake directory> [--today <yyyy-mm-dd>]` puts the part files of each system, kind and day into one file, for
every day except today (UTC). A lake that grows every hour has thousands of small files without it. Run it with the
Python of `lake.sh`, and **never beside `lake.sh`** on the same lake.

```
"$LAKE_PYTHON" -I -B tools/lake/parquet/merge.py <lake directory>
```

The new file is named by the lowest and highest `seq` of the old ones, holds their rows in `seq` order and is counted
against them before it takes their place. A file `.merge` in the lake names what is being replaced: a run that was
stopped is finished or undone by the next one, so no row is lost or left twice. A question asked between the rename
and the removal of the old files of one folder sees those rows twice. `LAKE_MEMORY` holds here too. Exit codes: 0 done,
1 usage, 2 the directory is no lake, 3 the files of a folder overlap or the counts differ, and nothing of it is removed.

## Tests

`tests/test_lake.py`, run by hand from the repository root with the built tools:

```
LAKEPRINT=<lakeprint> LAKEGEN=<lakegen> LAKE_UV=<uv> UV_CACHE_DIR=<cache under /data> LAKE_TEST_TMP=<dir under /data> \
  python3 -I -B -m unittest discover -s tools/lake/parquet/tests
```

`lakegen` is `//tools/lake/print:lakegen`. Without the variables the tests skip.

- `test_duckdb_reads_every_column_back`: every printed row comes back with every column, its type, and its place.
- `test_merge_keeps_every_row_of_closed_days`, `test_merge_stopped_between_the_steps_is_finished`: the merged lake
  holds the same rows, today's folders are left alone, and a run killed before or after the rename ends the same.
- `test_a_rerun_after_a_crash_gives_each_row_once`: the script is killed at each call of `uv`, `mv` and `sync` in turn,
  run again, then run once more after the raw file grows; each time the lake equals that of a run with no crash.
- `test_old_days_are_unknown`: a lake with old files (no `version` column) and new rows answers one query over both,
  with empty for old and `0` rows and no row stored as `0`.
- `test_the_lake_goes_on`: marks from before carry the lake across the change with no row twice and none missing.
- `test_readme_version_join_uses_index`: the view above gives each row the last `rt.version` before it with its number,
  of its own system; the number is read out of the payload.
- `test_two_files_with_the_same_number_are_two_programs`: two lakes with the same system, `seq` and number give two
  digests, and the question over the digest finds the program that both files share.
