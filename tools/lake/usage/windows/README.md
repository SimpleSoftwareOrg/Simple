# tools/lake/usage/windows

`usage-windows NOW_MS` reads the lines of `usage_limit` (`tools/lake/usage/record`) from standard input and writes one line
per account and window: share, reset and forecast (`tools/lake/usage/window`). It knows no clock and opens no file.

The input is sorted by account, window and time, each in byte order. The program holds one window at a time, so their number
has no limit. Of two samples with equal time the first one counts.

## Columns

Tabs between the columns, whole numbers, times in milliseconds since 1970, UTC. **Unknown is an empty field.**

| Column | What |
|---|---|
| account, window | as in the input |
| used_ppm | newest share in parts per million |
| reset_ms | next reset |
| reset_inferred | `1`: whole weeks were added to an older reset, `0`: it was stated |
| rate_ppm_per_hour | present pace |
| early_end_ms, late_end_ms | when the window will be empty, as a range; an unknown late end is open |
| state | `empty`, `stale`, `no-rate`, `unknown-reset`, `lasts`, `may-empty`, `empties` |
| newest_ms | time of the newest sample |

## Exit codes

| Code | Meaning |
|---|---|
| 0 | done, also for an empty input |
| 1 | usage |
| 2 | a line is not valid or not in order; standard error names its number |
| 6 | the output cannot be written |

On any code but 0 the output is not complete and must be thrown away. All memory is static, about 3 KB.

## Tests

`usage_windows_test`: rows, order, equal times, a failing output. (`tools/lake/usage/command`: removed on 31 December 2026, last in 63113b7d2.)
