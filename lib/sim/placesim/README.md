# lib/sim/placesim

Runs a list of jobs through any placement rule and any prognosis, with whole numbers and the same result each time. It is
about placing only: no network messages, no crashes, no node programs. Pure; all storage is one `placesim` of the caller.

| Part | Content |
|---|---|
| `placesim_plan` | up to 24 machines, up to 65,536 jobs sorted by the time they were asked for, a rule and a prognosis as functions |
| `placesim_job` | the truth: run time and processor time at reference speed, memory and disk space; the last two may be unknown |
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

Not simulated: slowing by disk or network, agent sessions. Both stay limits of the rule.

## Limits

A machine has at least one core and a speed of 100 to 100,000. Times lie below 2^48 ms, and run and processor time of all jobs
together are at most 2^38 ms (8.7 years). So no sum can overflow.

## Tests

`placesim_time_test` and `placesim_claim_test` have hand-computed cases, `placesim_rule_test` planted rules and 100 random lists.
