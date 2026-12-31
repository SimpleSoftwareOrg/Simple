# tools/lake/figures

The minute lines that `tools/hwmeter keep` writes on several machines, as one Parquet file a day, and one command that asks a question over them
together with the events of a lake of `../parquet`.

```
python3 -I -B tools/lake/figures/figures.py add FIGURES LAKE
python3 -I -B tools/lake/figures/figures.py ask FILE.sql LAKE [EVENTS [VIEWS.sql]]
```

DuckDB is `duckdb==2.0.1`, started through `uv run --offline`: the package must already be in the cache of `uv` (`LAKE_UV` names the program).

`FIGURES` has a folder for each machine with its files `hw1m-*.csv`; how they come there is not this tool's work. `add` writes
`LAKE/minutes/YYYYMMDD.parquet`, a file for each UTC day in a file's name, with the columns of `lib/fmt/hwline`, sorted by machine and time. A
line that a crash has cut is left out, a line that stands twice counts once. Only days whose `.csv` files came, grew or went are written again, each by a
rename; the lines of the old Parquet file stay in it, also when a `.csv` file has gone. A second run at once waits for the first. A file with another
first line stops its day only; the others are written, and the exit code is 2.

`ask` prints the answer with tabs, the names of the columns first. The question finds these views:

| View | What |
|---|---|
| `minutes` | the lines, and `time` as a UTC time. Each minute has three: `fold` is `mean`, `min` or `max` |
| `events` | with `EVENTS`, the folder of `../parquet`: its rows, kinds as numbers |
| those of `VIEWS.sql` | views for each kind (`../names/typed.py` was removed on 31 December 2026, last in 63113b7d2) |

For example, with the views of the application `factory`: how much of the machine `one` was free in each hour, and how many programs began then.

```sql
WITH begun AS (
    SELECT date_trunc('hour', make_timestamp(head_time_us)) AS hour, count(*) AS programs
    FROM factory.run__proc_started WHERE head_time_us > 0 GROUP BY hour
)
SELECT date_trunc('hour', time) AS hour, avg(cpu_free) / avg(cpu_size) AS free, any_value(programs) AS programs
FROM minutes LEFT JOIN begun ON begun.hour = date_trunc('hour', time)
WHERE machine = 'one' AND fold = 'mean' GROUP BY 1 ORDER BY 1
```

Exit codes: 0 done, 1 usage, 2 a folder, file or question cannot be used.

Tests: `python3 -I -B tools/lake/figures/tests/test_figures.py`. The hosted checks have no `uv`: there only `PlainTest` runs (which days are written
and from which files, first lines, words, the start with the pinned DuckDB), and the tests that write and read real Parquet files are named as
skipped. Run them by hand before a change goes to main.
