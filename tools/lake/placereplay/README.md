# tools/lake/placereplay

Replays recorded jobs to compare rules for placing them.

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
| `placereplay_machines_fuzz`, `placereplay_classes_fuzz`, `placereplay_jobs_fuzz` | what is accepted lies within the limits |
