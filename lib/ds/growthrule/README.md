# lib/ds/growthrule

Are the machines too small now, and when will they be full? Pure, whole numbers only, no clock. It says nothing about free disk
space, sends nothing and advises no purchase.

## Now: `growthrule_now_of`

| Given | Meaning |
|---|---|
| `minutes` | one row for each minute, the newest first: the jobs that **started** in it, entered with `growthrule_add_job`. An empty row is all zero |
| `waiting` | all jobs that wait at this moment, summed anew for each question. A job is in one of the two, never in both |
| `held_ms` | how long each dimension held the job up; the caller measures that |
| `fits_empty` | an empty machine could take the job. If not, it is not counted: it would wait for ever on any farm |
| `before` | the last answer that was a statement. The caller keeps it over answers with `GROWTHRULE_NO_STATEMENT` |

- **The mean wait alone decides.** Above 60 s over all jobs of the last 60 minutes: `GROWTHRULE_SHORT`. It ends below 20 s. The
  booked share is handed through and is no condition.
- **Why the mean.** Small jobs pass large ones, so the middle job of an overfull farm waits 0 s. In a replay of a day laid five
  times over itself, 42% of the hours had a mean above 60 s, and in 9 of 10 of these the middle wait was below 60 s.
- A job that still waits counts with its age.
- Below 10 jobs, and before 60 rows are there, there is no statement.
- The dimension is the one with the longest `held_ms`; equal: memory, processors, disk, network. If all are 0, there is none.
- 60 s, 20 s, 60 minutes and 10 jobs are fields of `growthrule_rule`; `growthrule_usual` gives them. A sum that 64 bits cannot
  hold stays at `UINT64_MAX`.

## Ahead: `growthrule_ahead_of`

`booked_milli` is the booked share of one dimension in each hour, per mille, **the oldest first**, `GROWTHRULE_UNKNOWN` where
there is none. The last 14 whole days count, back from the newest hour. The `growthrule_table` (848 bytes) is room to work in.

- A day is the mean of its known hours, and counts with 12 of 24. At least 48 known hours and two days are needed.
- The slope is the middle of all slopes between two days. The level is the middle of the days, each moved along that slope to the
  newest one. So one wild day among 14 decides neither.
- Less than 7 days left: `GROWTHRULE_FULL_SOON`. Without growth `hours_left` is `GROWTHRULE_NEVER`; what is full has 0.
- **"Full" is the mean of a whole day at `full_milli`.** With 1000 that is late: in the replay the waits were long with 65% of the
  processors and 73% of the memory booked. A caller who wants to hear it earlier gives a smaller number.

## Tests

`growthrule_now_test` and `growthrule_ahead_test` cover each rule at its edge. `growthrule_random_test` compares 20,000 hours and
3,000 series with a second, plain computation. `growthrule_fuzz` does the same with drawn input: up to 3 minute rows, with the
usual limits or others, and up to 400 hours, with figures and a `full_milli` of up to 2,000,000.
