# tools/lake/sessionplay

Runs simulated agent sessions and their builds across a farm of machines to find how many fit at the same time and which
dimension fills first.

    sessionplay MACHINES SESSIONS SEEDS

It plays 5, 10, 20, 30, 40 and 50 sessions at the same time through `lib/sim/placesim` with `lib/ds/placerule` and
`lib/ds/accountroom`, and compares each session with the same session alone.

## Output

Prints the counts of machines, accounts and seeds, then one row for each level:

| Column | Meaning |
|---|---|
| `sessions` | how many sessions begin together in a wave |
| `per_hour` | all ended sessions divided by all simulated hours, over all waves and seeds (rounded down) |
| `alone_ms` | mean time alone of the ended sessions that can be compared; 0 when there are none |
| `slower_percent` | how many percent longer these sessions took together than alone (rounded up; 0 also when there are none) |
| `uncompared` | ended sessions that do not end when they run alone, so `alone_ms` and `slower_percent` leave them out |
| `stopped` | stops of sessions and builds |
| `not_ended` | sessions and builds that did not end: they fit no machine, need more than their account ever gives, or nothing could go on |
| `first_full` | the dimension that was full first, by the time in its day: `none`, `memory`, `space`, `processor`, `disk`, `network` or `account`; of two at the same time the one named first here |

At the end it prints `up to N`: the largest level where `slower_percent` is at most 20 and `uncompared`, `stopped` and `not_ended` are 0, or
`up to 0`. A smaller level may miss that bar.

*Alone* means: the same moments for peaks and builds, on the same machines, with nobody else and without the limit of an account.
So waiting for an account counts as slower. A session can be stuck alone and still end in the farm: alone it takes the machine
that its own build needs, in the farm that machine was taken and it got another one.

The same seed always gives the same output bytes. Seeds run from `1` through `SEEDS` (1 to 1,000).

## Accounts and waiting builds

- Accounts are the sixth dimension, checked with `lib/ds/accountroom`. Session number i uses account i modulo their count. A
  session without room in its account waits until its run fits, also inside a window. What a wave used stays used for the next one, until the window is reset.
- A session's builds need no agent (`ACCOUNTROOM_NOT_NEEDED`). When a session waits for a build of its own while its account is
  full, the build goes on ahead of waiting sessions, then its session.
- Sessions at rest can hold the memory that their builds need, so that nobody can go on. Then the day of this seed ends, and
  they show in `not_ended`.

## Input files

Tab-separated text with a fixed header, whole numbers without sign or leading zero, each line ending with `\n`. Names have 1
to 32 visible ASCII bytes and are unique within their file. An empty field is refused except `disk_ops` and `net_kib` in
`MACHINES`, where empty means no limit (0).

| File | Columns | At most |
|---|---|---|
| `MACHINES` | `name cpu_milli speed memory_kib space_kib disk_ops net_kib held_s` | 24 rows |
| `SESSIONS` | `account window_s left_ppm fresh_ppm hour_ppm kind rest_ms rest_cpu_milli rest_memory_kib rest_space_kib safe_peak_kib peak_kib peak_count peak_ms build_count build_ms build_cpu_milli build_memory_kib build_space_kib` | 64 rows |

Limits checked and refused:
- `MACHINES`: `cpu_milli` from 1,000, `memory_kib` and `space_kib` from 1, all to `DEMAND_LARGEST`; `speed` from 100 to 100,000; the others from 0 to `DEMAND_LARGEST`.
- `SESSIONS`: `window_s` from 1 to 8,640,000; `left_ppm` and `fresh_ppm` to 1,000,000; `hour_ppm` to 1,000,000,000; `kind` to 7; `rest_ms` from 1 to 86,400,000; `rest_memory_kib` from 1 to `DEMAND_LARGEST`; `peak_count` and `build_count` to 16; `peak_ms` and `build_ms` to 86,400,000, `build_ms` from 1 when there are builds; the others from 0 to `DEMAND_LARGEST`. `rest_ms * rest_cpu_milli / 1000` and the same for a build are at most `DEMAND_LARGEST`.

## Waves over an invented day

Each level and seed plays an invented day of 24 hours. A wave is `sessions` sessions, asked for within the first quarter of
their rest time (at most 60 s), with peaks and builds at moments drawn from `lib/sim/simrng`. The next wave begins when the one
before has ended, whatever the speed of the machines, so there are never more than `sessions` at a time. No wave begins after
24 hours, nor when 65,536 jobs could be passed. Disk space that ended jobs hold (`held_s`) counts within a wave and not in the next.

A wave whose work passes the limit of `placesim` (2^38 ms) gives `SESSIONPLAY_E_LIMIT`.

| Exit code | Meaning |
|---|---|
| 0 | done |
| 1 | usage (`SEEDS` not 1 to 1,000 or wrong argument count) |
| 2 | an input file cannot be read or is too large, a line is refused, or a wave passes the limits of `placesim` |
| 6 | the output cannot be written |

## What it does NOT do

No real agents, no prices, no faults, no network messages, no disk file sets (`placesim_moving`). All memory is static.
All example data in tests is invented.

## Tests

- `sessionplay_read_test`: valid parsing of both files, optional empty fields, every refusal with its exact line number, and limits at and above each boundary.
- `sessionplay_run_test`: same seed gives identical bytes; nobody is slower on an empty farm; waves wait for each other and for accounts; blocked builds and sessions that cannot end alone are shown; `up to N`; a full farm, and tight accounts on a fast machine, with 50 sessions over an invented day stay under 20 s of processor time.
- `sessionplay_fuzz`: arbitrary bytes into both readers stay within limits and never crash.
