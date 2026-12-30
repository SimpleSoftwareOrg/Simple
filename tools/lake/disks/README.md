# tools/lake/disks

Writes the size of folders with their limits, and the wear of disks, into the lake, and the wear once more for tools/hwwarn.

```
python3 -I -B tools/lake/disks/disks.py CONFIG import
```

Uses the standard library, `../tables/lake.py`, `../tables/lake_files.py`, and `duckdb==2.0.1` through `uv run --offline`. It starts neither `smartctl` nor `factory-disk`, deletes nothing, and gives no alarm.

## Configuration

| Line | Meaning |
|---|---|
| `lake FILE` | required once: configuration of `../tables` (lake folder, `machine`, `free`, `most`) |
| `watch FILE` | output of one whole run of `factory-disk watch` |
| `folder LABEL ROOT NAME` | ROOT 0 to 7, NAME as in `diskline` (blank is `%20`, not `-`), not `other`; at most 256 |
| `limit LABEL GB` | 1 to 999999 (1 GB = 1,000,000,000 bytes), for a configured label or `other`; at most 64 |
| `reports DIR` | folder with `LABEL.json` or `LABEL.TAG.json` (`TAG`: 1 to 64 of `A-Z a-z 0-9 _ -`); at most 4096 `.json` files |
| `disk LABEL` | 1 to 16 lines when `reports` is set |
| `wear FILE` | small text file for `tools/hwwarn`; needs `reports` |

Labels have 1 to 32 of `a-z 0-9 -`. Paths are absolute or start with `~`. `watch` or `reports` is required; `folder` and `limit` need `watch`. Duplicate `folder`, `limit`, or `disk` lines are refused.

```
lake /srv/lake/lake.conf
watch /srv/disk/watch.txt
folder caches 0 build-out
folder caches 1 store
folder photos 0 photo%20album
limit caches 5
limit other 1
reports /srv/smart
disk nvme0
disk sata0
wear /srv/disk/wear.txt
```

## Tables and output

- `folders`: `machine`, `run` (empty), `ticket` (empty), `time` (file modification time; more than 1 s in the future is refused), `folder`, `bytes`, `files` (entry count, folders included), `limit_bytes` (empty without a limit), `whole` (see below). Unconfigured and hidden folders sum into `other`.
- `whole` is false when a folder of the label has state 1 to 3, was found and not measured, or has no `S` line while its root is unreadable or the run was not done (`E` with 0). `other` is never whole when any root is unreadable or the run was not done.
- Watch input is all or nothing: the last line must be a whole `E` line whose count matches the `S`, `N`, and `G` lines before it. Duplicate folders or roots keep their last line.
- Folder output words: `no-limit`, `over` (bytes above limit, even when not whole), `below` (whole and at or below limit), `not-known` (not whole and at or below limit), `not-measured` (no row, exit 4), `not-there` (no row, exit 0). `other` without a row is printed only when it has a limit. Any label with a `folder` line (and `other` with a limit) gives exit 4 when a folder was found or could not be looked for without an `S` line. A least size (state 1 to 3) alone is exit 0.
- `disks`: `machine`, `run`, `ticket`, `time` (`local_time.time_t`, never filename or file time; in the future is refused), `disk`, `used_percent`, `written_bytes`, `errors`, `hours`, `temperature`, `spare_percent`, `spare_least`, `passed`.
- Reports must be regular files up to 4 MiB, `json_format_version` starting with 1, `smartctl.exit_status` without bits 0 or 1 (higher bits still count), and at least one of the seven numbers. The general fields win over `nvme_smart_health_information_log`; SATA device statistics need `flags.valid` true. Numbers must be whole integers 0 to 2^63-1 (temperature from -100); booleans, floats, and strings are stored as empty, while 0 is kept.
- Disk output words: `fresh`, `old` (more than 129,600 s old; exit 4), `none` (exit 4). Unconfigured report names are counted and never printed.
- Wear file: `disk LABEL AT_S USED SPARE SPARE_LEAST ERRORS` (`-` for empty), last look per UTC day, last 14 days including today, oldest first (at most 224 lines; empty when no rows). Re-runs keep earlier rows of the same day and skip rewriting unchanged files.

## Inputs and limits

Somebody else writes the inputs atomically:
- `factory-disk watch 0 LIST ROOT... > FILE.new`, then rename. `LIST` holds at most 32 folder numbers (`none` lists them in `N` lines). On a busy disk folders can be skipped; give `other` a limit only when `LIST` includes every folder of those roots, or each run exits 4.
- As root, `smartctl --json -x /dev/... > LABEL.json.new`, then rename (`-x` includes SATA device statistics).

**Serial numbers stand in the reports themselves.** This program stores none, but the reports folder stays private. Give a new disk a new label: `hwwarn` keeps a failure as long as its lines stay in the wear file.

The views of `../tables` do not know these tables. Query them with `lake.py CONFIG ask`. `time` is in UTC and holds no zone, so compare it with the UTC time:

```sql
SELECT folder, bytes, limit_bytes
FROM read_parquet('LAKE/folders/*/folders-*.parquet')
WHERE bytes > limit_bytes AND time >= (now() AT TIME ZONE 'UTC') - INTERVAL 1 DAY
ORDER BY bytes - limit_bytes DESC;
```

Exit codes match `../tables/lake_files.py`: 0 done, 1 usage, 2 config, 3 lake folder, 4 missing/old/damaged/unmeasured source (the rest is stored), 5 no room, 6 DuckDB or write error, 7 lock busy.

Not compared with a report of a real disk yet: the invented examples follow the form of smartctl 7.5 as we know it.

## Tests

CI does not run them:

```
uv run --offline --no-project --with duckdb==2.0.1 python -I -B tools/lake/disks/tests/test_disks.py -v
```
