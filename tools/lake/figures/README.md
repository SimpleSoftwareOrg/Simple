# tools/lake/figures

The minute lines that `tools/hwmeter keep` writes on several machines, as one Parquet file a day, and one command that asks a question over them
together with the events of a lake of `../parquet`.

```
tools/lake/figures/figures.sh add FIGURES LAKE
tools/lake/figures/figures.sh ask FILE.sql LAKE [EVENTS [VIEWS.sql]]
```

`LAKE_DUCKDB` names the program of DuckDB 2.0.1, as for `../parquet`.

`FIGURES` has a folder for each machine with its files `hw1m-*.csv`; how they come there is not this tool's work. `add` writes
`LAKE/minutes/YYYYMMDD.parquet`, a file for each UTC day in a file's name, with the columns of `lib/fmt/hwline`, sorted by machine and time. A
line that a crash has cut is left out, a line that stands twice counts once. Only days whose `.csv` files came, grew or went are written again, each by a
rename; the lines of the old Parquet file stay in it, also when a `.csv` file has gone. A second run at once waits for the first. A file with another
first line stops its day only; the others are written, and the exit code is 2.

`ask` prints the answer with tabs, the names of the columns first; a sign that is not for reading becomes a blank. A line of the question that
begins with a dot is refused, for it would be a command of DuckDB's program. The question finds these views:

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

Tests: `tools/lake/figures/tests/test_figures.sh`. The hosted checks have no DuckDB: there a program stands in that writes down what it is told
(which days are written and from which files, first lines, words, two runs at once), and the tests that write and read real Parquet files are
counted as skipped. Run them with `LAKE_DUCKDB` before a change goes to main.
