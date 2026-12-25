A copy of the event lake in which the words of people do not stand, for everybody who asks how often and how long.

```
python3 -I -B tools/lake/bare/bare.py CONFIG
python3 -I -B tools/lake/bare/bare.py CONFIG check
```

CONFIG is a private text file outside the repository with two lines, each once and needed: `lake DIR` (the folder of `tools/lake/parquet`) and `names FILE` (the listing printed by a program of `../names`). Both are full paths without `*`, `?` and `[`. Blank lines and `#` lines are left out.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | done |
| 1 | wrong call |
| 2 | configuration, names or `harmless.txt` cannot be used, or a mark names a text, its length or bytes; nothing in the copy is touched |
| 3 | `lake` has no `marks` file, or `LAKE/bare` does not have mode 0700 |
| 6 | DuckDB does not start, or a file is damaged or cannot be written |
| 7 | another run is at work |
| 8 | `check` only: row counts differ between the full lake and the copy |

Errors on standard error name a kind, a field or a line number, never a value of CONFIG or of an event. DuckDB error text is not printed.

## Layout and columns

`LAKE/bare/<system>/<kind>/<day>/part-<first seq>-<last seq>.parquet` (zstd), plus `LAKE/bare/made`, `lock` and `work` (empty between runs). The full lake is only read.

Each file holds `head_system`, `head_kind`, `head_seq`, `head_cause`, `head_time_us`, `head_received`, `head_origin_system`, `head_origin_seq`, `head_version` (empty for 0 or files without `version`), then the columns that `typed.columns_of(kind, harmless)` returns. `payload` is never copied, nor a hash or length of it. A kind without marked fields, or not in `names`, keeps its head alone so counts match; the number of unknown kinds is reported on standard error. A payload shorter than its fixed part keeps its row with empty columns, but `tail_records` then holds the largest possible number of records, all without values; of a record cut off at the end of a payload, a field that is missing completely is empty, and a field cut in its middle can hold a wrong number. So take the number of records from the count column, never from the length of `tail_records`. Marked `u8` arrays with count above 1 are refused (exit 2).

`made` holds one line per kind: system, kind and the SHA-256 of the SQL (macros, `lake_none` and query) that produced its files. A kind whose files are being made again has no line until all of them are done.

## Order of a run

1. Read CONFIG, check `marks`, start DuckDB, open and lock `LAKE/bare` (mode 0700).
2. List both lakes and build SQL and digests for every kind in the full lake.
3. Empty `work` and remove copy files whose full file is gone.
4. Find the kinds whose digest differs from `made` (missing or damaged `made` counts as empty). Take their lines out of `made`, make their files again, then write `made` with all digests. So a run that breaks off here is repeated, also when the marks were changed back meanwhile.
5. Make missing files.

Each file and `made` are written under `work`, synced, renamed into place and their folders synced.

## Notes

- **What is harmless is decided in `../names/harmless.txt`, by a person.** This program lets through what stands there, and nothing else. A new field is content until then.
- **After a line was taken out of `harmless.txt`, run it at once:** until this run has ended, old files still hold the field.
- **The copy still tells something:** time, order and cause of each event, and how many there were. It says nothing about who may read it; a view or a folder is no lock (#1481 gives the process that may open nothing else).
- Give the newest listing. With an old one a new kind has its head alone, and gets its columns with the next listing.
- Measurements are not copied: they hold no content. A removed full file is removed here too. Old states of the disk (snapshots, backups) are not reached.

## Tests

```
python3 -I -B tools/lake/bare/tests/test_bare.py -v
```

DuckDB 2.0.1 is started through `uv run --offline` (`LAKE_UV` names the binary). The test is red if DuckDB cannot start.
