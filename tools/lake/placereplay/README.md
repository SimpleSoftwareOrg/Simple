# tools/lake/placereplay

Replays recorded jobs to answer two questions: how much better is a rule for placing them, and how much would a perfect
prognosis still give?

    placereplay MACHINES CLASSES JOBS COPIES SEEDS [DECISIONS]

It runs each rule (arrival order with the first machine that fits; `lib/ds/placerule`) with each of four prognoses through
`lib/sim/placesim`:

| Prognosis | What it knows |
|---|---|
| `fixed` | the first values of the class file |
| `statistics` | `lib/ds/costbook` with 4,096 rows, filled only by jobs that have ended |
| `true memory and disk space` | the same, and the true memory and disk space where they are recorded |
| `all true` | every recorded figure |

**Read the result as a direction, not as seconds.** The recorded times were measured under the old placement, where jobs already
slowed each other down, and a day laid over itself is not a busier day.

- **COPIES** lays the recorded time several times over itself, to show a full farm. Each copy but the first is moved by a time from
  the seed; what passes the end of the record comes in at its start. A copy has kinds of its own, so it does not teach another
  copy; classes are shared. **SEEDS** runs seeds 1, 2, 3 and so on. Both are 1 to 1,000.
- Times are brought to reference speed with the speed of the machine a job ran on. A job without run time or processor time is left
  out and counted. A job without memory or disk space is placed with the value of its kind or class, is never stopped for it
  and teaches nothing. An unknown figure of disk operations or network claims 0.

- `placerule` is told that a processor time is `guessed` when `costbook` had no run of the kind or the class. So with `fixed` every
  job is a guess, with `all true` none.

## Output

First how many jobs lack each figure. Then one line for each prognosis and rule with the figures of `placesim`, and in
`pushed_out` how many ends pushed a row out of `costbook`. They are means over the seeds, rounded up, so that a rare stop does not
show as 0.

Then one line for each prognosis: by how many percent `placerule` is faster in the mean (cut towards 0), how many more stops it
has over all seeds, and in how many seeds it was slower. The goal is `reached` when it is at least 5% faster and has no more stops.

**DECISIONS** is written only with one copy and one seed: a line for each placed job under `placerule` with statistics, in the
order the tries ended. `job` is the row in the job file, `forecast` is 0 for statistics (later the version of a model). Then come
what was allowed before a stop, the nine values used, where each came from (`kind`, `class`, `first`, `stop`, `nothing`), and the
truth. Times are at reference speed, an unknown figure is empty. A job that was stopped has a line for each try.

| Exit code | Meaning |
|---|---|
| 0 | done |
| 1 | usage |
| 2 | an input file cannot be read, a line is refused, there are more than 65,536 jobs with all copies, or the machines or the whole work are outside the limits of `placesim` |
| 6 | the output cannot be written |

On any code but 0 the output is not complete. All memory is static, about 50 MB.

## The three files: `placereplay_read.h`

Text with tabs, a fixed header, whole numbers without sign or leading zero, each line with its line end. **An empty field is
unknown**, never 0. A reader answers 0, or the number of the first line it refuses; then nothing it wrote may be used. All
storage is the caller's; names point into the text.

| File | Columns | Must be there | At most |
|---|---|---|---|
| Machines | `name cpu_milli speed memory_kib space_kib disk_ops net_kib held_s` | all but `disk_ops`, `net_kib`; the first four figures not 0 | 24 |
| Classes | `class`, then the nine figures of `lib/ds/demand` as first values | `memory_kib`, `space_kib` and both safe values | 64 |
| Jobs | `asked_ms kind class machine end`, then the seven measured figures of `demand` | the time, class, machine and end | 65,536 |

- `speed` is per mille of a reference machine. `held_s` says how long the outputs of an ended job stay. An unknown limit for disk
  operations or network is no limit.
- `kind` is a 64-bit digest as a decimal number; empty and 0 mean "no kind".
- Jobs are sorted by `asked_ms`; equal times are allowed. `machine` is where the job ran and `class` what it belongs to: both
  must stand in their files, where each name stands once. A name has 1 to 32 visible bytes.
- `end` is `exit`, `wall`, `memory` or `disk`. After `memory` or `disk` that figure is only a lower bound, after `wall` the run time
  is: it is read as unknown.
- `known` counts, for each of the seven figures, the jobs that have it.

Real job files name projects and their habits. They stay outside this repository; the files in the tests are invented.

## Tests

| Test | Covers |
|---|---|
| `placereplay_read_test` | every field of all three files; what is unknown stays unknown |
| `placereplay_refuse_test` | each refusal with its line number |
| `placereplay_guess_test` | what each prognosis knows and when, and what is a guess; copies; rows pushed out; the lines of DECISIONS |
| `placereplay_play_test` | the whole output for 200 invented jobs, the goal, the arguments; with `fixed` at most 2% slower than first fit over 1 to 4 copies together |
| `placereplay_machines_fuzz`, `placereplay_classes_fuzz`, `placereplay_jobs_fuzz` | what is accepted lies within the limits |
