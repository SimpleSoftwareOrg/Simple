# lib/ds/buildtimes

Are builds as fast as promised? Each promise is one row: "the first red within 20 seconds in 9 of 10 cases". For each row the
module says whether it holds, how far away it is, and since when it is broken. Pure, whole numbers only, no clock. A
`buildtimes_series` (about 2.1 KB, of the caller) belongs to one goal.

**A goal** has a project, a kind (any number of the caller), the most targets (0: any), a limit in ms, and what is measured:

| Figure | Time | Builds |
|---|---|---|
| `WAITED` | waited | all |
| `FIRST_RED` | waited + first red | with a red |
| `ENDED` | waited + ended | red or not |
| `GREEN` | waited + ended | without a red |

**Start goals** (`buildtimes_start_goals`): `FOLDER` waited 2 s, first red 20 s; `LATEST` green in 3 minutes for a small change
(at most `small` targets, 1 or more) and in 10 for any; `GOOD` ended in 10 minutes, red or not.

**A line** is one ended build. `waited_ms` runs from the question to the start of the engine; `first_red_ms` (0: no red) and
`ended_ms` run from that start. `UINT32_MAX` means not known. 0 targets means not known too, and counts as small.

## Rules

- A series keeps the last 512 times of its goal, so `FIRST_RED` looks at the last 512 builds with a red.
- **Reached** means at least 9 of 10 within the limit: 18 of 20, 461 of 512. Below 20 times the answer is `TOO_FEW`, and only
  `count` and `faults` are filled.
- `missed_since_ms` is the end of the build that lost the goal. It stays until the goal is reached again, then it is 0.
- **Middle** and **nine of ten** are times that were measured, never a mean; of two in the middle the lower one.
- **A machine fault** adds 1 to `faults` and changes nothing else. `faults` counts since `buildtimes_begin`.
- A wait that is not known gives no time to `WAITED`; the other figures then hold the time of the build alone. Without a known
  first red or end there is no time for a figure that needs it. A sum above 32 bits is `UINT32_MAX`.

## For the caller

- One line for each **question**, none for its parts. 150 targets built as 75 and 75 are one line with 150, not two small ones.
  Its wait goes to the start of the first part, its end is that of the last part.
- Never leave out a machine fault: set `fault`. Show `faults` beside good times.
- Leave out an answer for which no engine ran, a stopped build, and one that proved nothing. They are fast and say nothing.
- `FOLDER` is for the question after an edit, not for repeats of the night or lines broken on purpose.
- The module keeps nothing on disk. After a restart give it the last lines again.

`buildtimes_sorted_test` and `buildtimes_fuzz` compare every answer with a plain sorted list of the last 512 times.
