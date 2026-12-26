# tools/lake/things

Numbers about tickets, comments and commits as Parquet in the lake of ../tables, to be asked with SQL together with commands and builds.

```
python3 -I -B tools/lake/things/things.py CONFIG import
```

DuckDB is `duckdb==2.0.1`, started through `uv run --offline`. `LAKE_UV` names the `uv` program, `UV_CACHE_DIR` its cache.

## Configuration

A private text file outside the repository. Blank lines and `#` are left out. A wrong line stops the program with its number before anything is made. A path is whole or begins with `~`, and has no `*`, `?` or `[`.

| Line | What |
|---|---|
| `lake DIR` | once, needed; the same folder and lock as `../tables` |
| `free GB` | once, needed; free space needed before importing |
| `most GB` | at most once; largest size of the whole lake (40 without it) |
| `machine NAME` | at most once; label for the column `machine` |
| `things DIR` | at most 16; `out` of `ticketwords` or `commits` (holds things too) |
| `commits DIR` | at most 16; `out` of `commits` |

At least one `things` or `commits` line is needed.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | done |
| 1 | usage |
| 2 | configuration cannot be read or has a wrong line |
| 3 | lake folder cannot be used or has another mode than 0700 |
| 4 | a source cannot be read, has another form, or gives no row; its table stays as it is |
| 5 | too little space is free, or the lake is as large as it may be |
| 6 | DuckDB does not start, or a file cannot be written |
| 7 | another import is at work |

## Tables

`LAKE/<table>/<yyyy-mm>/<table>-<yyyymmdd>.parquet`, zstd; rows without a time go to `LAKE/<table>/unknown/<table>-unknown.parquet`.
Both tables start with `machine`, `run` (always empty), `ticket` and `time` (TIMESTAMP, UTC). Unknown values are empty.

| Table | Columns after the four |
|---|---|
| `things` | `project`, `id`, `kind`, `state`, `author`, `link`, `replaced_by`, `title_size`, `text_size` |
| `commits` | `project`, `digest`, `pull`, `tickets`, `files`, `added`, `removed`, `folders`, `merge` |

`ask` finds the tables through the views of `views.sql`, which must also stand in `../tables/views.sql`. `things.sql` holds the three examples:

```
python3 -I -B tools/lake/tables/lake.py TABLES_CONFIG ask tools/lake/things/things.sql
```

`TABLES_CONFIG` is the configuration of `../tables`, a file of its own: `lake.py` refuses the words `things` and `commits`. Its line `lake` names
the same folder as here; `ask` needs only `lake` and `free`.

## Good to know

- **No title and no text**, only their sizes in bytes. The words stand in the text index, cleaned. A link holds the name of the project.
- **When a ticket was closed is not known here:** the sources do not say it. The first example counts, for the day on which tickets were opened, how many of them are closed now.
- The second example counts from the opening of a closed ticket to the **last** commit that names it behind `Closes`, `Fixes` or `Part of`; so a main ticket counts up to its last part.
- `kind` is `ticket` for pull requests too; their link has `/pull/`.
- A source folder in which no line is good stops its whole table. One project whose lines are all damaged, beside a good one in the same folder, does not: its rows are gone, and only the count on standard error tells it.
- A project without `about.json` stops its whole table. A project that is taken out of the sources is gone from the table too.
- The file of an old day changes when something of that day changed in the sources: an old ticket that is closed now, a commit that was
  reverted later, a comment that is gone, an old project that is new here. Another `machine` line changes all files.

## Tests

```
python3 -I -B tools/lake/things/tests/test_things.py -v
```
