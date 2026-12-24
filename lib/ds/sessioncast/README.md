# lib/ds/sessioncast

What a whole run of an agent will need, learned from the runs before it, and how many such sessions fit in a memory. Pure,
whole numbers only. The rows belong to the caller; a row is 432 bytes of plain data and all zero is empty, so the table can
be part of a folded state.

A session has two points: at rest it waits for the model and holds little memory; at a peak a build or a test runs inside.

| Part | Content |
|---|---|
| `sessioncast_add` | enters one ended run in the rows of its role, of its role and model, and of its size; true when an old row had to go |
| `sessioncast_expect` | six figures: run time, processor time, memory at rest, memory at the peak, disk space, written KiB |
| `sessioncast_session_of` | the forecast as a `demand_session`: middle values as expected, careful values as safe |
| `sessioncast_fit` | how many sessions fit in a memory |

## Forecast

- **Sizes** of a module: up to 200, 600 and 2,000 lines, and more. A run whose lines are `DEMAND_UNKNOWN` uses only the wider rows.
- **Ladder**, for each figure alone: role, model and size; role and model; role; the first value of the caller; else unknown.
  A row answers from 3 runs on. `from` names the step and `runs` says how many runs stand behind it, 3 to 16; it is 0 for a
  first value. Few runs, a wide row and a careful value far above the middle one mean a rough answer.
- **Middle** is the lower median of the last 16 runs.
- **Careful** is the 3rd largest of 16. With fewer runs it moves up: the 3rd largest from 14 runs on, the 2nd largest from 9,
  the largest below that. The 3rd largest of 3 would be the smallest one, below the middle.
- **Careful memory at the peak** is the highest of the last 16 plus 25%.
- A first value is taken as it is, without a margin.

## Stopped runs

A run that was stopped at a limit is never one of the 16. Its figures say "at least this much": they can lift the careful
value, never lower it, and leave the middle one alone. `raised` marks an answer that was lifted; at the peak the 25% come on
top. A stop counts in the row that answers and in the narrower ones, until 16 whole runs have followed the last stop there.
It takes an empty row but pushes none out.

`costbook` forgets a stopped job, and the question for its next try names what was allowed. An agent's run is not repeated by
itself, so here the row remembers. Asking for twice as much is left to the caller.

## How many fit

`sessioncast_fit` takes sessions in their order, starting again at the first after the last, up to `most`. All are at rest and
the two largest peaks happen together. `demand_session_of` gives rest and burst, `placerule_fits` says yes or no. Only
memory is looked at. The count ends at the first session that does not fit or whose memory is not known.

With 350 MiB at rest and 5,800 MiB at the peak, 50 sessions need 50 x 350 + 2 x 5,450 = 28,400 MiB, not 290,000.

## How often the careful value was enough

1,000 invented runs in one table: 3 roles, 2 models, modules of 0 to 3,999 lines, each figure spread by a factor of 1/8 to
3.4 around its typical value. The first 3 runs of each role, 9 in all, got no forecast. Of the other 991 the truth was at
or below the careful value:

| Figure | One day of 1,000 runs | 100 other days |
|---|---:|---:|
| Run time | 823 (83.0%) | 83.0% |
| Processor time | 834 (84.2%) | 83.1% |
| Memory at rest | 824 (83.1%) | 82.4% |
| Memory at the peak | 958 (96.7%) | 96.8% |
| Disk space | 819 (82.6%) | 82.6% |
| Written KiB | 805 (81.2%) | 82.6% |

`sessioncast_truth_test` holds these counts. The invented runs have no trend. Real ones may have: of the recorded
run times of 345 real runs in rough groups, 304 got a forecast, and 238 of them (78%) lay at or below the careful value. No
memory was recorded there.

## Table

A row is looked for in 8 slots from its hash. When others hold all 8, the one with the smallest `used_at` goes. `ended_at` is a
number of the caller that never falls. One run needs up to 3 rows.

## Tests

| Test | Covers |
|---|---|
| `sessioncast_expect_test` | the ladder, sizes, middle and careful values, the peak, unknown figures |
| `sessioncast_stop_test` | what a stopped run teaches, how long and where |
| `sessioncast_table_test` | which row goes; nothing is written outside 0, 3, 6 and 256 rows |
| `sessioncast_fit_test` | the edge of 50 sessions, mixes, unknown memory, a plain sum beside it |
| `sessioncast_truth_test` | the table above |
| `sessioncast_fuzz` | any runs, stops, questions and mixes: a stop never lowers an answer, careful is never below the middle, the count agrees with the plain sum |
