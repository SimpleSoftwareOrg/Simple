# lib/sim/placesim

Runs a list of jobs through any placement rule and any prognosis, with whole numbers and the same result each time. It is
about placing only: no network messages, no crashes, no node programs. Pure; all storage is one `placesim` of the caller.

| Part | Content |
|---|---|
| `placesim_plan` | up to 24 machines, up to 65,536 jobs sorted by the time they were asked for, a rule and a prognosis as functions |
| `placesim_job` | the truth: run time and processor time at reference speed, memory and disk space; the last two may be unknown |
| `placesim_moving` | optional: limits of disk and link for each machine, input files and written bytes for each job, a rule that sees them |
| `placesim_loads` | in `placesim` after a run: time lost at the disk, bytes moved and bytes written for each machine; all 0 after an empty or refused plan |
| `placesim_sessions` | optional: accounts using `lib/ds/accountroom`, session rest/peak memory, peak moments, and build-to-session links |
| `placesim_session_loads` | in `placesim` after a run: first full dimension and time, wait counts by dimension, peaks fired, peak overlaps above machine memory, ended sessions, their total time and stuck sessions; all 0 after an empty or refused plan |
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
| `left_waiting` | jobs that were never placed; 0 for `placerule` without `sessions` |
| `processor_permille` | cores in use of all cores, from the first asking to the last end |
| `booked_above_size` | how often a job was placed so that a machine was booked over its memory or disk space |
| `idle_while_fitting_ms` | how long machines without a job stood beside a waiting job that fits them, summed over the machines |

Agent sessions are simulated only when `sessions` is set in the plan. Without it, every figure is the same as before.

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

## Sessions and accounts

Only with `sessions` in the plan. Without it, every figure in `placesim_result` and `placesim_loads` is identical to before.

- **Rest and burst memory.** A session job is booked at its rest memory (`demand_session_of`). Its burst (`safe_peak_kib` less
  rest memory, or 0 when below) is added to `placerule_machine.burst_kib`, which holds the two largest bursts of the
  sessions on each machine. A session with unknown `safe_peak_kib` is counted in `never_fits`.
- **Peaks.** A session may carry up to 16 peak moments (`peak_count`, `peak_start_ms`, `peak_duration_ms`, `peak_period_ms`)
  and a true `peak_kib`. When `peak_count` is above 0 and `peak_kib` is known and above the allowed peak (`claim.memory_kib` +
  `burst_kib`), the session is stopped for memory after half of its work, as above. It enters again with at least twice the
  allowed peak, cut to the largest machine; its rest claim is only raised when the rest memory passed its own claim. When a
  peak begins, `peaks_fired` counts it, and `peak_above_size` too when the memory in use on the machine passes its size. A
  peak that ends at that moment is over.
- **Builds.** A non-session job may name an earlier session as its `parent_job`. It waits until that session has started. While
  a session has a build that was asked for and has not ended (or reached `never_fits`), or has done its own work before all
  its builds are done, it stays in `PLACESIM_WAITS_FOR_BUILD`: it uses no core and keeps its place, its rest memory, its burst
  and its account room. If a paused session was bringing a set of files, a job on the same machine that needs the set and is
  not paused goes on with it, from where it stands: one that waits for it, starts later or goes on after its own pause.
- **Who goes on.** Builds of sessions that have a place are tried first. While one of them finds no room, no session starts;
  other jobs still may. A session that starts gets its waiting builds tried before the next session starts.
- **Stuck sessions.** Sessions can still hold the memory that their own builds need. When nothing can go on, the run ends:
  `session_stuck` counts the sessions that then hold a place, their builds are in `left_waiting`. So ended + `never_fits` +
  `left_waiting` + `session_stuck` is the number of jobs.
- **Accounts (sixth dimension).** An account uses `lib/ds/accountroom` with up to 4 windows and 8 kinds; its shares are read
  anew at each question, so `sampled_us` never grows old. Off the window that runs now goes what the running sessions use
  until its reset, off the fresh window after it what they use then. For this a session is expected to end when its forecast
  says, or later, when the files still to come, its own work left and its longest build that was asked for take longer. A
  session that waits for a build without a place, or that has done its own work and waits for a build still to be asked for, has
  no known end and counts as one that never ends. A session that is still to start counts its own run and its longest build that
  was asked for. This is worked out again at every step. While a session still works, a build that is not yet asked for is not
  foreseen; when it comes, an account can be used beyond its window, and that excess is not carried on. The run of a session
  counts at the speed of the machine it would get. A session answered `FULL` or `UNKNOWN` waits and records
  `PLACESIM_DIM_ACCOUNT`.
- **A session that waits for a build while its account is full** does not block: a build needs no agent
  (`ACCOUNTROOM_NOT_NEEDED`), so the build goes on, then its session.
- **Waiting for room.** Room comes at a reset, and also inside a window: the later a run starts, the less of it lies before the
  reset. The run is woken at the first millisecond at which a job that waits only for its account can start: the part before the
  reset fits what is left, the part after it a fresh window. So a run longer than a whole window can start. While running sessions
  reach beyond the window after this one, a wake-up can find the account still full; this happens about once for each window, never
  millisecond by millisecond. A job that would find no machine is not woken for its account; it is tried again at the next event.
- **At most 64 looks.** For each job the search goes from one possible moment to the next, at most 64 of them. Windows in which a
  run is still too long because of its build are passed over in one look, so an account with one window needs only a few. With
  several windows a first common moment that lies dozens of resets away can be missed. Then the job is tried again at the next
  event (a job is asked for or ends, a peak, disk space goes), so it can start later than at the first possible moment, and other
  events can change when. A reset alone is no such event, or a job that never fits would wake for ever.
- **When nothing can come any more** the run ends, and the job stays in `left_waiting`, also when its first moment was missed.
- **First full dimension.** When a waiting job cannot be placed, the reason from `placerule` or `accountroom` is counted in
  `session_loads.wait_counts` at most once at one time; a session held back by a build counts the reason of the build. The
  first one sets `first_full` and `first_full_ms`.

| Limit | Value |
|---|---|
| Accounts | at most 64 (`PLACESIM_SESSION_ACCOUNTS`) |
| Peaks per session | at most 16 (`PLACESIM_SESSION_PEAKS`) |
| Parent build link | `parent_job < job`, parent is a session, child is not a session |

## Limits

A machine has at least one core and a speed of 100 to 100,000. Times lie below 2^48 ms, and run and processor time of all jobs
together are at most 2^38 ms (8.7 years). With `moving`: at most 4,096 sets, and the disk and link of each machine could serve all
jobs together within 2^38 ms. So no sum can overflow.

## Tests

`placesim_time_test` and `placesim_claim_test` have hand-computed cases, `placesim_rule_test` planted rules and 100 random lists.
`placesim_disk_test` and `placesim_files_test` do the same for disks and files, `placesim_moving_test` compares `moverule` with the blind
choice on an invented day. `placesim_session_test` covers rest and peak booking, waiting for builds, the account as the first full
dimension, limits, and a plan without sessions against the figures from before sessions existed. `placesim_session_edge_test`
covers paused bringers, accounts of paused and slowed sessions and single wait counting. `placesim_session_full_test` covers who
goes on, stuck sessions and stops; `placesim_session_account_test` reservations across resets, `placesim_session_wake_test` the
moments at which a waiting job starts, also after hundreds of windows, and that a build still to come does not wake it again and
again. `placesim_session_random_test` runs 3,000 random farms with and without other events in between: every job must end at the
same time.
`placesim_fuzz` and `placesim_session_fuzz` check invariants on random inputs.
