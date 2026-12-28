# run.keep

The pure module of the `run` subsystem of the `factory` system (#290). It is the only emitter of
`proc.start_wanted` and `proc.kill_wanted` for the factory. It keeps the state of every run in `run.table`, counts
each run's deadline in `clock.tick` seconds, and serves selector functions for the screen and the tools. The
catalog is `factory.run` (`systems/factory_work/run/catalog`). The module does no I/O, has no writable data, does
not allocate and does not recurse. It is not wired into `factory_system` yet; the first asker (#292 or #294)
adds the instance and binds the two requests to the process driver.

| Part | Content |
|---|---|
| module name | `run.keep`; descriptor `run_keep_module` |
| handles | `run.wanted`, `clock.tick`, `rt.started` |
| emits | `proc.start_wanted` or `run.refused` (1 per want), `proc.kill_wanted` and `run.lost` (at most 4 of each per tick), `run.lost` (at most 4 per start), `clock.wake` (at most 1 per step) |
| folds | `run.refused`, `run.project.set`, `run.lost`, all nine `proc` entries, `clock.tick`, `clock.wake`, `rt.started` into `run.table` |
| state | `run_table`, 4,168 bytes: 32 slots of 64 bytes, the last 128 runs of other projects, `starts`, `wake_s`, the counters `refused`, `strays`, `dropped` and `counts[8]` |
| scratch | 4,208 bytes: a copy of the table that the handler folds its input and its own records into, to compute the wake |

## The state machine

A handler decides on the table as it was before its record; only folds change the table.

| From | Record | Condition | Emits | To |
|---|---|---|---|---|
| none | `run.wanted` | the id is not in the table and fewer than 17 ordinary runs are live | `proc.start_wanted` with `starts`, `corr_id = task_id`, `deadline_us = time + wall` and the want's tail | requested (the start's fold: a free slot, else the slot of the oldest ended run; `left_s` = the deadline) |
| none | `run.wanted` | 17 ordinary runs are live | `run.refused {reason 1 at_capacity}` | none |
| any | `run.wanted` | the id is in the table | `run.refused {reason 2 duplicate}` | unchanged |
| requested | `proc.started` | | nothing | started |
| requested or started | `proc.exited` / `proc.killed` / `proc.timed_out` / `proc.unknown` | | nothing | exited / killed / timed out / unknown |
| requested | `proc.start_refused` | | nothing | refused |
| any but free | `proc.output_stored` | stream 1 or 2 | nothing | unchanged; the stream's chunk count + 1 and its last index |
| requested or started, no kill sent | `clock.tick` | the tick brings `left_s` to 0 | `proc.kill_wanted {reason 2 timeout_policy, grace 5,000 ms}` | unchanged; kill sent, `left_s` 8 |
| requested or started, kill sent | `clock.tick` | the tick brings `left_s` to 0 | `run.lost {reason 2 deadline}` | unknown |
| requested or started | `rt.started` | | `run.lost {reason 1 restarted}`, naming the kill request when one was sent, else the start request | unknown |
| ended, or no such run | a driver answer | | nothing | unchanged; `strays` + 1 |

"Live" is requested or started. "Ended" is exited, killed, timed out, unknown or refused. A run is in exactly one
slot. No run is ever started twice: only a want emits a start, and a want for a `run_id` still in the table is
refused.

## The project

The modules of a run ask for a program by its plain name (`gh-issue`, `git-push`) and for the folder `mirror`. `run.keep` is
the only one that starts programs, so it alone turns them into those of the run's project (`lib/fmt/project_rows`:
`gh-issue-p2`, `mirror-p2`), and no module can forget it. `run.wanted` keeps the plain words, `proc.start_wanted` has those of
the project. A program that all projects share keeps its name.

`run.project.set` says which project a run belongs to. A step names its run in its id. The steps of a publish and the
question about a pull request count by themselves, so there `task_id` is the run. The table keeps the last 128 runs that are
not of project 1; a run it does not know is of project 1. When a run leaves the table, `projects.dropped` keeps its number:
a run up to that number that is not in the table may be of any project, so a program or a mirror of a project is refused
for it (reason 1). The shared programs, such as those that remove files, still start.

## Deadlines in seconds

The deadline is `ceil(wall_limit_ms / 1,000) + 8` seconds. The 8 s margin covers:

- the driver's 5 s kill grace;
- its 1 s drain;
- two ticks of slack.

So the driver's own `proc.timed_out` normally arrives first.

- **The first tick only starts the count.** `missed` reaches back to the clock's previous tick, which may lie long
  before the run or the kill: the clock is silent while nobody asks. So every record that sets `left_s` (the start,
  the kill) also sets `fresh`, and the next `clock.tick` clears `fresh` and takes nothing off (ruling BJ5). While a
  run is fresh its need is 1 second. A deadline can end late, by the time to that first tick, but never early.
- **Counting.** Every later `clock.tick`, whether its time is known or not, lowers the `left_s` of each live run by
  `1 + missed`, stopping at 0. Seconds missed in a stall or a suspend count for every run that is not fresh.
- **The kill.** At 0, the run gets one kill request, and `left_s` is set to 8 again, fresh.
- **A stop.** The kill request of another module (`run.container`, `run.clone`) also sets `left_s` to 8, fresh.
- **Losing the run.** At 0 a second time, with still no answer, the run is lost.
- **A dropped record.** A live run left at 0 by a refused step expires at the next tick.
- **Many at once.** One tick sends at most 4 kill requests and reports at most 4 runs lost, those in the lowest slots
  first. The others stay at 0 and are taken at the next ticks; the wake stays 1 second while one of them waits. With
  all 21 live runs due at once the last one is taken 5 seconds late. A handled run leaves 0 (a kill gives it 8 s, a
  loss ends it), so no slot waits for ever. The limit keeps the worst step of the tick small; the folds are unchanged.

The wake follows `lib/mod/clock/catalog/README.md`:

- The need is the least `left_s` of the live runs, at least 1, and 1 while one is fresh. It is never a data time.
- A want posts with `clockwake_after_step`, a tick with `clockwake_after_tick`, and a start with
  `clockwake_after_start`. Each computes the need on the scratch copy after folding its own records.
- `run_keep_clock_probe` names `run.table` and `wake_s`.

## A restart

The driver of an older start is gone, so no requested or started run can be working any more. The fold of
`rt.started` shows each of them as unknown at once and marks it `unreported`: its `run.lost {restarted}` is still
to be sent. A marked run takes none of the places of a live run, and its slot is not given to another run.

The start sends at most 4 `run.lost`, and every later `clock.tick` sends at most 4 more (deadline losses of that
tick count in those 4), so that the records of one step stay inside its budget. The wake is 1 second while a run is marked. The order is agent containers first (ids
without step bits), then the other steps, then stop helpers; inside each, the older request first. A second start
before all are sent marks the newer runs too and goes on in the same order. An end that still arrives for a
marked run (`proc.exited`, `killed`, `timed_out`, `unknown` or `start_refused`) counts as a stray and takes the mark
off: the run has been reported, so no `run.lost` follows. It stays unknown.

**A child can get two ends after a restart:** `run.lost` from here, then `proc.unknown` from the process driver, which
never performs a start again that it is given a second time. Both stay. A start that was asked for may never be delivered
again (`lib/rt/evhost/README.md`), so holding `run.lost` back would leave some runs with no end, and waiting for the
driver would still not rule out two. Instead every handler of both takes the second as nothing: no state changes and no
event is sent (only this module counts it as a stray). The `*_ends_test` of each module holds that, in both orders.

**Restarts in a row.** Four restarts in a row with 17 new runs asked for before each leave 28 runs marked and fill all 32 slots. No
action is needed: 4 are reported each second, so all are reported after 7 seconds, and a want is refused only while
no slot is free.

**A stop by a person** does not queue behind the deadline kills: `run.container` sends its kill in the step of the
stop itself, whatever the tick has still to do, and the tick sends no second one.

## Capacities

| Constant | Value | Past it |
|---|---|---|
| `RUN_KEEP_ACTIVE_MAX` | 17 live ordinary runs | `run.refused {at_capacity}` |
| `RUN_KEEP_HELPERS_MAX` | 4 live stop helpers, on top of the ordinary runs | `run.refused {at_capacity}` |
| `RUN_KEEP_LOSS_MAX` | 4 runs reported lost in one step after a restart | the next tick |
| `RUN_KEEP_TICK_MAX` | 4 kill requests and 4 losses in one tick | the next tick |
| `RUN_KEEP_SLOTS` | 32 runs kept, live and ended | the oldest ended run gives up its slot |

**Stop helpers.** A run id with bit 63 set is a stop helper: a short run (such as `docker kill`) that ends another
run, started by `run.container` (#292). Ordinary run ids stay below 2^63. A helper is accepted only while its target
(the id without bit 63) is live and being killed, or was lost at a restart (unknown, from an older start),
and fewer than 4 helpers are live, whatever the number of ordinary runs, so a stop always has room. An ordinary want is refused once 17 ordinary runs are live, and any want, a helper's too, when no slot is free: a slot is free when it holds no run, or an ended one whose loss is not still to be reported. At most 21 runs are live
at once, so an app that starts helpers sets the process driver's `run_limit` to 21.

**Why 17.** The factory can ask for 16 programs at one time with four runs: two of each run that is prepared, works or
ends (a run that ends has its removal, harvest or scan beside `factory-said`), two publishes, four discards, one
question about a pull request and one reading of the issues. One place more is for the disk watch.
`apps/factory/app/factory_programs.h` checks the sum.

## Selectors

`run.table` is the selector. These functions read it; each is safe with NULL:

| Function | Answer |
|---|---|
| `run_keep_find(table, run_id)` | the run's slot, or NULL |
| `run_keep_of_task(table, task_id, ids, capacity)` | how many runs the task has, writing at most `capacity` ids in slot order |
| `run_keep_last_output(slot, stream, &index)` | true and the last `proc.output_stored` index of stream 1 or 2, false when none was stored |
| `run_keep_count(table, state)` | runs in that state; 0 for free and past 7 |
| `run_keep_active(table)` | live runs, helpers included |
| `run_keep_helpers(table)` | live stop helpers |
| `run_keep_helper_id(run_id)`, `run_keep_target_of(id)`, `run_keep_is_helper(id)` | the helper id of a run (bit 63 set), the run a helper id stops, whether an id is a helper id |
| `run_keep_need(table)` | the wake need |

## Values from stored records (ruling T1)

- Ranges. Every index is bounded, counters saturate at `UINT32_MAX`, and `1 + missed` is summed in 64 bits. A
  stream outside 1 to 2 is a stray. The deadline of a stored wall limit of `UINT32_MAX` is 4,294,976 seconds.
- A stored start that is dropped. This happens when the start's `run_id` is already in the table, or when all 32
  slots are live or marked; it adds 1 to `dropped`.

## Files

| File | Content |
|---|---|
| `run_keep.h` | the state, the capacities, the descriptor, the selectors |
| `src/run_keep_rules.c` | live states, lookups, the deadline, the selectors and the need |
| `src/run_keep_fold.c` | the folds |
| `src/run_keep_on.c` | the handlers |
| `src/run_keep_send.c` | the scratch copy, the sends that also fold into it, and the clock probe |
| `src/run_keep_glue.c` | the glue of `runtime.md` 5.2: thunks, tables, the read accessor and the emits |
| `tests/run_bench.*` | the kit bench over the subsystem `run` |
| `tests/run_keep_test.c` | wants, refusals and every driver answer |
| `tests/run_keep_time_test.c` | deadlines, idle time before a run or a stop, stalls, the kill, the loss, a late answer, restarts |
| `tests/run_keep_select_test.c` | the selectors, the counts, the full table, stored values |
| `tests/run_keep_fuzz.c` | any sequence of wants, answers, ticks, restarts and stored records against the invariants |
