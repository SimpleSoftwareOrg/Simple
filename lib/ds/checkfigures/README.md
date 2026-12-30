# lib/ds/checkfigures

What each check costs, catches and cries wolf about: one row for a check in a corner of the tree. Pure, whole numbers only, no
clock. A corner is a small number of the caller for a part of the tree.

The caller owns the rows (96 bytes each, plain data; all zero is an empty table) and gives the same capacity with every call.
`rows[0]` to `rows[checkfigures_count(..) - 1]` are all rows, without a gap. They stand in the order they came until a check
leaves: then the last row takes the free place, and a pointer or an index from before is no longer good. Only the functions
write the rows: the two links at the end of a row find it by its hash and are no figures.

| Call | What it does | Refused when |
|---|---|---|
| `checkfigures_put` | sets the figures of a row to the totals since its version began | check or version 0, smaller totals, a lower series, table full |
| `checkfigures_miss` | counts one miss | check 0, table full |
| `checkfigures_back` | notes in `back_runs` the runs at this return to `always` | no such row |
| `checkfigures_leave` | takes out the rows of a check in all corners, with their misses | no such row |
| `checkfigures_find`, `checkfigures_count` | one row or `NULL`; how many rows are used | |
| `checkfigures_most` | the upper limit of the chance of a catch in the next run | |

A refused or repeated put changes no byte.

## Rules

- **Totals, not differences.** The same totals twice are `CHECKFIGURES_REPEATED`. A day that was not sent is in the next totals.
- **Smaller.** In the same version and series five figures may not fall: `runs`, `wait_ms`, `processor_ms`, `wait_timed` and
  `cpu_timed` (`CHECKFIGURES_SMALLER`). All others may move, because a day that comes late can turn a false alarm into a catch.
- **Known times.** `wait_timed` and `cpu_timed` are the runs whose waiting time and processor time are known. An average divides
  by them and not by `runs`; with 0 there is none.
- **Series** is a number of the caller for one way of counting. When the counting was repaired, a higher one may bring any totals
  (`CHECKFIGURES_APPLIED`). A lower one is refused, also with another version: `CHECKFIGURES_OLD_SERIES`.
- **Another version** starts again in the same row (`CHECKFIGURES_NEW_VERSION`). The table cannot see which of two versions is
  the older one: when a caller has totals of both, it puts those of the present version last.
- **After another version and after a higher series** the figures are those of the new totals, and `back_runs` is their number of
  runs: only what comes later counts as new. So the old totals of a version that comes back make nothing rare. Only the misses
  stay. The first version of a row begins at 0. The table does not look at the other corners: for a new corner of a check whose
  version has changed before, the caller calls `checkfigures_back` after the first totals.
- **Misses** are not part of the totals, because they are reported one by one. A miss of a check without a row makes a row with
  version 0 and no runs; the first totals fill it. The same miss told twice counts twice.
- **Full.** A new row is refused with `CHECKFIGURES_FULL` and none is pushed out. Known rows go on. The largest table has 65,535
  rows; what is above that is never used.
- **At most.** `checkfigures_most` gives millionths: (catches + 2 x root(catches) + 3) / runs, which is 3 / runs without a catch.
  2 x root(catches) and the result are rounded up to whole numbers, and the result is at most 1,000,000. With 0 runs it is
  `CHECKFIGURES_NOT_KNOWN` (0); with a run it is never 0.
- The figures are not compared with each other: more reds than runs are taken as they are.

A check that comes back in every corner needs one `checkfigures_back` for each of its rows: walk over the rows.

## Tests

| Test | Covers |
|---|---|
| `checkfigures_most_test` | quiet runs, catches, rounding, no runs, the largest numbers |
| `checkfigures_put_test` | repeated totals, versions, misses, the runs at a return |
| `checkfigures_right_test` | what may fall and what may not, series, 300 new runs together with `lib/ds/checkrule` |
| `checkfigures_leave_test` | a check leaves a full table of 1 to 31 rows from each place, one of 32 rows from the first, middle and last place, and in all corners |
| `checkfigures_table_test` | a full table, corners, 0 to 8 and 65,536 rows, nothing written outside |
| `checkfigures_random_test` | 100,000 random totals, with misses, returns and leaving checks between them, against a plain list |
| `checkfigures_fuzz` | any calls on tables of 0 to 63 rows against the same list |
