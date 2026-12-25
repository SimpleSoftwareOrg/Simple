# lib/sim/placesim

Runs a list of jobs through any placement rule and any prognosis, with whole numbers and the same result each time. It is
about placing only: no network messages, no crashes, no node programs. Pure; all storage is one `placesim` of the caller.

| Part | Content |
|---|---|
| `placesim_plan` | up to 24 machines, up to 65,536 jobs sorted by the time they were asked for, a rule and a prognosis as functions |
| `placesim_job` | the truth: run time and processor time at reference speed, memory and disk space; the last two may be unknown |
| `placesim_moving` | optional: limits of disk and link for each machine, input files and written bytes for each job, a rule that sees them |
| `placesim_loads` | in `placesim` after a run: time lost at the disk, bytes moved and bytes written for each machine; all 0 after an empty or refused plan |
| `placesim_run` | refuses a plan outside the limits, else runs it to its end |

## Rules of the simulated world

- **Order of events** at one time: jobs end, held disk space goes, new jobs come, waiting jobs are placed.
- **The prognosis** is asked once when a job enters and again after each stop, with what was allowed before (unknown: never
  stopped for it). It gets each end and each stop when it happens. The forecast does not change while a job waits.
- **The rule** sorts the waiting jobs and picks a machine for each; others may pass a job that does not fit. It sees the speed of
  each machine.
- **Machine.** Jobs share the cores. A job uses processor time / run time threads. Threads beyond the cores add 30% of a core, up
  to twice the cores, and nothing after that. All jobs of a machine slow down alike. A speed of 500 needs twice the time.
- **Own claim.** When the true memory or disk space passes the claim, the job is stopped after half of its work, whatever else
  runs there. It enters again at once with its number and the time it was first asked for. Its new claim is at least twice
  what was allowed, cut to the largest machine, also when the prognosis forgets it. An unknown figure uses what was claimed.
- **Held disk space.** What an ended job used stays on the machine for `held_s` seconds and the rule sees it. A stopped job
  leaves nothing.

## Result

Times run from asking to the end and count jobs that ended; the 90th of 100 is the smallest answer that 90% do not pass.

| Figure | Meaning |
|---|---|
| `short_ninety_ms` | the 90th for jobs with a run time under 60 s |
| `longest_wait_ms` | longest time from asking to the first start |
| `stopped` | stops; one job can have several |
| `never_fits` | jobs that fit no empty machine, or were stopped with the memory or disk space of the largest one |
| `left_waiting` | jobs the rule never placed; 0 for `placerule` |
| `processor_permille` | cores in use of all cores, from the first asking to the last end |
| `booked_above_size` | how often a job was placed so that a machine was booked over its memory or disk space |
| `idle_while_fitting_ms` | how long machines without a job stood beside a waiting job that fits them, summed over the machines |

Not simulated: agent sessions. They stay a limit of the rule.

## Disks and files

Only with `moving` in the plan. Without it, or with nothing but zeros in it, every figure is the same as before. A limit of 0
is no limit. These limits are the truth; `disk_operations_per_s` and `network_kib_per_s` in the size of a machine stay what the rule books.

- **Sharing**, for disk operations, disk bytes and link each alone. A job wishes its amount spread over its run time, at the pace
  the cores of the machine give it. When the wishes pass the limit, all who use this part get the same share of their wish and
  run that much slower. A job goes at the smallest of its shares, at least a millionth. An unknown amount wishes nothing.
- **Files.** `set` is the number of a set of files, from 1; 0 is none. `set_kib[set - 1]` is its size. The first job with a set on a
  machine brings it before it runs, and wishes the whole link for it. Others with the same set wait until it is there. None
  of them uses a core meanwhile, but their claims are booked. This time is not in `longest_wait_ms`.
- **Staying.** A set stays while a job uses it, then `keep_s` seconds; at exactly that moment it is gone. It leaves earlier when
  claims, held space and unused sets together pass the disk space: the one used longest ago first, then the lower number.
- **Space.** While a job uses a set, its space is part of the claim of the job. The rule does not see the space of unused sets.
- **The rule** `place` of `moving` gets for each machine the bytes that are missing (of a set on its way: what still comes) and what one more
  move would get of the link now, 10^15 without a limit. So `lib/ds/moverule` can be used. `NULL` takes the rule of the plan.

| Figure | Meaning |
|---|---|
| `disk_lost_ms` | summed over the jobs: time x (1 - share), when the share of the disk is the smallest of the job; each stretch rounded down |
| `moved_bytes` | size of each set when a job begins to bring it. Writing it to the disk is not counted elsewhere |
| `written_bytes` | `written_kib` of each job that ended there, half of it when it was stopped |

## Limits

A machine has at least one core and a speed of 100 to 100,000. Times lie below 2^48 ms, and run and processor time of all jobs
together are at most 2^38 ms (8.7 years). With `moving`: at most 4,096 sets, and the disk and link of each machine could serve all
jobs together within 2^38 ms. So no sum can overflow.

## Tests

`placesim_time_test` and `placesim_claim_test` have hand-computed cases, `placesim_rule_test` planted rules and 100 random lists.
`placesim_disk_test` and `placesim_files_test` do the same for disks and files, `placesim_moving_test` compares `moverule` with the blind
choice on an invented day. `placesim_fuzz`: every job ends once, and a plan without the new figures gives the old result.
