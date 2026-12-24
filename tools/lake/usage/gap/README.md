# tools/lake/usage/gap

`usage-gaps STATE_DIRECTORY NOW_MS` reads `answers.tsv`, `owners.tsv` and the sorted `limits.tsv`, and writes `gaps.tsv` into
the same folder: how much of each weekly limit was used while no counted answer of the account ran. It knows no clock.

**The number is a lower bound.** One small answer explains a large rise, and use just before a drop is invisible. Possible causes:
use on another machine, sessions without an owner, transcripts that were gone before they were counted, runs of the factory whose
streams are not configured. The `run.ledger` of the factory holds sums without answer ids and is not read.

## `gaps.tsv`, 6 columns

One line per account and weekly window with at least one sample, in the order of `limits.tsv`, tabs between the columns. Shares
are in parts per million; 10000 is one point.

| Column | What |
|---|---|
| account, window | as in `limits.tsv` |
| used_ppm | the sum of all rises |
| unexplained_ppm | rises without an answer of the account; empty when not assessed |
| no_account_ppm | how much of `unexplained_ppm` lies at the time of an answer without an account; empty when not assessed |
| state | `assessed`, or `not-assessed`: the account has answers that know only the change time of their file |

## Rules

- **Weekly** is `seven_day`, `seven_day_...`, `seven_day:...` and every name that ends in `-weekly`. Others are left out.
- **Rise.** The difference of two samples in a row. After a drop of at least 1 point the new value itself; a smaller drop is no
  rise. A line without a share (a refusal, an anchor) is no sample. Of two samples at one time the first counts.
- **Explained** when an answer of the account lies between 30 minutes before the first sample and the second sample. Time is
  kept in steps of 10 minutes, and the steps at both ends count as a whole.
- The account in the row of the answer wins over `owners.tsv` (`tools/lake/usage/owner`).
- **400 days.** One bit per account and step is kept for the 57,600 steps up to `NOW_MS`. An answer outside of them is counted and
  explains nothing. A rise is judged only when all its steps lie inside; otherwise it is in no column.
- One answer with a file time marks all windows of its account as `not-assessed`, unless it is older than the 400 days.

## Exit codes

| Code | Meaning |
|---|---|
| 0 | done; standard error says `outside N`, the answers outside of the 400 days |
| 1 | usage |
| 2 | `owners.tsv` or `limits.tsv` is not valid or not in order; standard error names the lines |
| 3 | `answers.tsv` is damaged or has no line end at its end |
| 5 | a limit is full: 16 accounts and the answers without one, 4,096 owners, or a table above 652 KiB |
| 6 | the state folder cannot be written |

On any code but 0 `gaps.tsv` is as before. It is replaced as a whole. A missing input is an empty one. All memory is static,
about 2.3 MB.

## Tests

`usage_gap_test` (the rules), `usage_gaps_edge_test` (bad input, full tables, a failing folder) and `usage_gap_fuzz`: random
answers and samples give the same three sums as a search through the list of answers.
