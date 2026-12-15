# tools/dump/golden: the full-size old goldens of phase 6 (T694a)

`plan/wave5/port.md` section 9. Before the old code is deleted, the old runner's answers on the two full-size synthetic
logs of `plan/wave5/convert-report.md` are recorded once, from the tag `wave5-old-final`, so that the new side can still
be compared with the old one afterwards. They are not committed to the public repository (99 MiB): they live under
`/data/simple-cache/golden/` on the workstation, and `full.sha256` here holds the hash of each of their 64 files.
Every test that runs in hosted CI reads goldens committed in the repository instead (`tools/parity/cases/*/data/golden`,
`tools/dump/new/golden`, `tools/loggen/tests/data`); this check is local and nightly evidence only.

| Directory | Made by (release builds at `wave5-old-final`) |
|---|---|
| `<log>/cases/` | `loggen_tool 7 365 normal` (days365, 4 files) or `loggen_tool 7 0 fill` (fill, 10 files) |
| `<log>/log/club.dlog` | `parity_old seed`, then `parity_old run` of every case file in order: 3,730,616 and 18,067,744 bytes |
| `<log>/transcripts/` | the transcripts of those runs |
| `<log>/old.dump` | `check_dump_old <log>/log`: 11,315 and 111,156 lines |
| `<log>/sweep/` | `parity_readsweep old.dump 2027-01-10 2028-01-20` (days365) or `2027-01-10 2027-02-10` (fill), at the last case second plus 7,200, credential `token:caller01`; `old/` the old runner's transcript of each case file on a copy of the log: 3 and 7 files |
| `<log>/new/events.raw` | `convert_check <log>/log club.dlog` at `tools/convert` of 2026-12-15, the last revision that had it (the converter was deleted when the owner closed the rollback window) |
| `<log>/ticks/` | `day.case` (25 `ticks 5` an hour apart from the last case second plus 3,600), the old runner's transcript on a copy of the log and the old dump after it |

## The check

```
tools/dump/golden/full.sh <bin> [<golden>]
```

`<bin>` holds release builds of `//tools/dump/new:check_dump_new` and `//tools/parity/new:parity_new`; `<golden>` defaults to `$SIMPLE_GOLDEN`, else `/data/simple-cache/golden`. For each
log: the files match `full.sha256`; the new dump of the converted file (`<log>/new/events.raw`) equals
`old.dump`; every sweep case gives the old transcript on `parity_new`, with the text room of a "nearly full" warning
masked on both sides (ruling CR: the new pools are smaller, the bytes used are the same) and a sync status reply whose
stamps are each the old one less exactly a minute accepted as the boot lead (ruling CU6 (2), named in the output); the
day of ticks gives the old
transcript and the old dump after it. New-only selectors (`DUMP_NEW_NEW_ONLY`) are not printed by `check_dump_new`, so
they need nothing here. Exit 0 equal, 1 a difference (printed), 2 usage or a missing program, 77 skipped: without the
golden directory the script prints `full-golden: SKIP: ...` and never passes silently. `FULL_GOLDEN_LOGS` picks the
logs (default `days365 fill`). The fill log needs `hostsim_settle_until` in the runner (its payment-request backlog
owes more than 600 s after a start); about an hour per log on the workstation.

`tools/tests/test_full_golden.py`: the skip, a changed golden, a missing program, the 64 hashed files.
