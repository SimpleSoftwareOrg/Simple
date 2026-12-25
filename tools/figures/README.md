# tools/figures

Makes two small tables for a screen out of what two programs already know: how far each account is, and how busy each machine is.

```
python3 -I -B tools/figures/figures.py OUT [--windows FILE] [--meter FOLDER]...
```

`OUT` must exist. `--windows FILE` (at most once) is `windows.tsv` from `tools/lake/usage/command` (output of `usage-windows`, 10 tab-separated columns, no head line). Each `--meter FOLDER` is the `OUT` of one `hwmeter keep` (`tools/hwmeter`). Each table is written to `.NAME.new` in `OUT`, synced, and moved into place with `os.replace`.

| Exit | Meaning |
|---|---|
| 0 | both tables were written, and every meter folder gave a row |
| 1 | wrong call |
| 2 | `OUT` cannot be written |
| 3 | an input is missing or cannot be used; stderr names each reason. Each table goes its own way: one without any usable input stays as it was and does not hold up the other. One bad meter folder among several costs only its own row |

## Tables

Tabs between columns, a first line with names, a line feed after every line, ASCII, times in milliseconds since 1970 (UTC). At most 256 rows and 65,536 bytes (`lib/drv/figurefile`).

`accounts.tsv` (in input order): `account`, `window`, `used_ppm` (millionths, may exceed 1000000), `start_ms` (`reset_ms`), `start_certain` (`reset_inferred` inverted: `0` gives `1`, `1` gives `0`, empty stays empty), `speed_ppm_per_hour`, `early_end_ms`, `late_end_ms`, `state`, `newest_ms`.

`machines.tsv` (one row per machine, sorted by name; the newer row wins on duplicates): `machine`, `newest_ms`, `cpu_size` (thousandths of a thread), `mem_size_kib` from the newest `mean` line of `hw1m-*`; `curve_end_ms` (now, rounded down to 10 s); `cpu_permille` and `mem_permille` (60 comma-separated numbers, oldest first, weighted by `span_ms`, ending at `curve_end_ms`, from `one` lines of `hw1s-*`); `read_kib`, `write_kib`, `net_in_kib`, `net_out_kib` (KiB/s), `cpu_heat`, `disk0_size_kib`, `disk0_free_kib`, `disk1_size_kib`, `disk1_free_kib` from the same `mean` line.

- An empty field is not known, never 0. The numbers of the last minute are often empty, because `hwmeter keep` writes once a minute.
- Run it by a timer, once a minute, one run at a time. It measures nothing, and it gives no opinion on whether an account is on course. With one input missing on purpose the exit code is 3; a unit of systemd says `SuccessExitStatus=3`.
- `state` was worked out at the last run of `usage.py`; no column tells that time. `newest_ms` is the time of the newest sample, not of that run; it is empty for a window with refused calls only.
- A `hwmeter` that has less than 2 GiB of free space writes no seconds: then the curves are empty and the rest goes on.
- `goals.tsv` is written by hand: `account`, `goal_percent` (90 means 90%), `off_points` (how many points off are fine), tabs between them, a head line, a line feed at the end.

```
account	goal_percent	off_points
nora	90	5
```

All figures are to be looked at. Nothing may decide on them.

## Tests

They run by hand and in the shared checkout:

```
python3 -I -B tools/figures/tests/test_figures.py
```
