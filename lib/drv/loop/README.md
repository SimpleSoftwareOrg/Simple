# loop: the driver loop

`lib/drv/loop` is the small frame every driver of the new server plugs into (`plan/wave5/host.md` section 4.1 with
its part "T546b", decisions D18, D22, D23, D34, D37). It binds each outlet of the application to a driver, gives the
host its one delivery function, turns the drivers and runs the host for a bounded number of steps. It owns no file
and no socket and allocates nothing: the loop value (declared `static` by the root) and the tables it copies at init
are all its memory. Clock ticks are the clock driver's (`lib/drv/clock`, slot 0 of the root); the loop's own tick part
was removed with the dense clock (P724, P751; lead's waiver of 12-15). `drvport.h` is the first block of section 4.1
with the wait-set types and `drv_ops.report`/`drv.watch_max` added; `drvloop.h` is the second block as "T546b" revises it (the
enum `DRVLOOP_RUN_STEPS` added after the first enum, `drvloop_config` and `drvloop` replaced by the revised blocks).

| File | Concern |
|---|---|
| `src/drvport.c` | `drv_inlet_push`, `drv_inlet_retry`, `drv_inlet_give`, `drv_inlet_give_again`, `drv_inlet_holding`: a driver's push with hold on `FULL` |
| `src/drvloop.c` | `drvloop_init` and its checks (the wait port's refusals included), `drvloop_deliver`, `drvloop_wait_ms` |
| `src/drvloop_run.c` | `drvloop_turn`: the drivers' turns, the slow turns, the wait set, the bounded run, the space reading |

## The turn

`drvloop_turn(loop)`:

1. A loop never initialised: `DRVLOOP_ARG`. A stopped loop does nothing and answers its stop code again. A host
   that is not open stops the loop (`DRVLOOP_HOST`, `host_rc` `EVHOST_NOT_OPEN`); nothing below runs.
2. Every driver turns once, in array order. Before each turn the loop checks that the host is still open (a driver
   push that failed as a defect closes it; the loop then stops as in step 1). Each turn gets a `drv_turn`:
   - `wait_ms`: 0 for every driver but the last; the last (the socket driver, by the root's order) gets
     `drvloop_wait_ms`, read right before its turn, so 0 while the previous turn left work or an earlier driver of
     this turn queued input. Right before the last driver's turn the loop collects the wait set (below): if at
     least one entry was reported it calls the wait port once and the last driver gets `wait_ms` 0; if none was
     reported nothing is called and the last driver gets `drvloop_wait_ms` exactly as without a wait port;
   - `watches`, `watch_count`: the driver's own slice of the last wait set it reported, NULL and 0 when it
     reported none; each entry's `ready` mask is what the wait port marked in the wait just done;
   - `away_ms`: monotonic milliseconds from the end of this driver's previous turn (`turn_ended_ms[i]`) to the
     start of this one, 0 at its first turn and when the clock reads earlier than that end, at most `UINT32_MAX`;
   - `starts`: `evhost_starts`;
   - `outside_ms`: milliseconds since this driver's previous turn began in which the driver named by `config.outside` (its slot + 1, 0 for none) had its
     turn, without the wait it was given: how long outside calls held up this driver. At its first turn all of them since the start;
   - `accept`: false while any driver's `busy` is true, asked right before this turn (J8);
   - `low_space`: the loop's `low_space` as the previous turn left it (step 4).
3. **A bounded run.** `evhost_run` with an `evhost_ran`, again while it answers `EVHOST_OK` and the steps of this
   turn are below `DRVLOOP_RUN_STEPS` (64). A run that answers `EVHOST_OK` with 0 steps has used up its budget on a search in
   the event file: it ends the turn too, so the drivers get theirs before the search goes on. `work_left` is set when the run stopped
   at the bound or in a search (`host_rc` `EVHOST_OK`), and cleared when it stopped at `EVHOST_IDLE` or `EVHOST_LOW_SPACE`. Any other result stops the loop
   with `DRVLOOP_HOST`; `host_rc` keeps the last result.
4. **Low space.** The loop reads the host's figures with `evhost_space_read` (the reading taken at the start of the
   last `evhost_run`, the one every push of the next turn is checked against). `low_space` is true when the run
   said `EVHOST_LOW_SPACE` or `free_bytes < push_mark`; the turn then answers `DRVLOOP_LOW_SPACE`, else `DRVLOOP_OK`.

`drvloop_wait_ms(loop)` is 0 for a stopped or uninitialised loop, while `work_left` is set and while a host inbox holds
input (`evhost_has_input`: an input in any system's inbox or a ready wait, ruling CU3 of P751: a tick or an answer
pushed earlier in the turn is stepped in that turn, not after a sleep; an idle loop still waits); otherwise the least of
every driver's `idle_ms` and `DRVLOOP_WAIT_MAX_MS` (1,000). The clock driver's `idle_ms` is the time to its next due
second.

`drvloop_stay_awake(loop)`, called between two turns, sets `work_left`, so that the next turn looks at every driver without a sleep. It is for work
in small pieces that nobody waits for.

While `low_space` is set the loop never waits 0 for an input: a held or queued input cannot go in before space returns,
so queued input is not counted and a driver that answers `idle_ms` 0 counts as `DRVLOOP_WAIT_MAX_MS`. A shorter
`idle_ms` above 0 still bounds the wait, an entry of the wait set still ends it, and `work_left` still makes it 0. The
free space is read again at every turn, so the loop goes on at most 1 second after space returned.

### A slow turn

One thread turns every driver, so a driver whose turn takes long keeps all the others waiting. The loop measures each
driver's turn with the monotonic clock, from the two readings it takes for `away_ms`, and tells the port that
`drvloop_tell_slow(loop, slow)` gave it after `drvloop_init`:

| Field | Meaning |
|---|---|
| `slow.context` | the port's context, passed back unchanged |
| `slow.say` | `void (*)(void *context, uint8_t driver, uint32_t millis)`: driver `driver` (its index in the table) took `millis` ms, more than `DRVLOOP_SLOW_MS` (50) |

The port is optional: without the call nothing is said. The call is false, with nothing changed, for a loop that is not
initialised and for a port without its function; `drvloop_init` forgets the port. Each driver is
told at most once in `DRVLOOP_SLOW_EVERY_MS` (60,000), counted from the end of the turn that was told. The figure goes to the
port only: never into an input, so never into the event file or a replay. The root writes it as one line
(`lib/drv/rootserve`). What it does not see:

- The `wait_ms` a driver was given does not count: only the time beyond it does. The last driver may come back early from
  its wait and then work; work that fits into the rest of that wait is not told.
- The bounded run after the drivers' turns (steps, group writes, every `take`) belongs to no driver's turn and is not
  measured.

### The first driver (slot 0)

The driver in slot 0 is the loop's first driver (the clock driver of `plan/wave5/perf-ticks.md` section 6, P723).
Two rules of the loop, both true whatever the driver does:

- It turns first in every turn: the drivers turn in array order and slot 0 is first (`the_first_driver_turns_first`).
- An input it holds is offered again before any `take`. `drv.inlet` (last field, NULL by default) is the driver's
  own `drv_inlet`; only slot 0's is read. `drvloop_deliver` offers the held input of slot 0's inlet before it calls
  any `take` (also slot 0's own). A held input of another driver is never offered by the loop: it goes in at that
  driver's own retry. With `inlet` NULL nothing changes.

Order of one turn: the drivers' turns in array order (each retries its own held input first, D22), the bounded run,
and inside the run for every delivery the held input of slot 0, then the `take` of each bound driver.

### The tick guarantee

The guarantee that a due tick reaches a flooded inbox is the clock driver's: it turns first and its held tick is
offered before any `take`, by the two rules above. Its tests are `lib/drv/clock`'s `drvclock_flood_test` (the P724
acceptance: a driver that refills an inbox at every `take` cannot keep the clock slot's ticks out of it). The loop's
own flood tests went with its tick part.

### The wait set

A driver reports the descriptors it wants to wait on through the optional `report` member of `drv_ops` and `watch_max` on `drv`:
`drv_report_fn report = uint32_t (*)(const void *self, drv_watch *watches, uint32_t capacity)` and
`uint32_t watch_max`, the most entries it can report. `report` NULL means it reports none and `watch_max` must be 0;
every driver built with a `drv_ops` designated initialiser that does not name it stays at NULL (and `watch_max` 0), so every driver
today reports none. `drvloop_init` refuses `watch_max` above 0 without `report`, and refuses the sum of all
drivers' `watch_max` above `DRVLOOP_WATCHES` 32.

Each `drv_watch` carries `int32_t descriptor` (a plain integer the loop never interprets), `uint8_t interest`
(`DRV_WATCH_READ` 1, `DRV_WATCH_WRITE` 2 or `DRV_WATCH_BOTH` 3) and `uint8_t ready`, a bit mask the wait port
sets from `DRV_WATCH_READ`, `DRV_WATCH_WRITE` and `DRV_WATCH_HANGUP` (4), 0 when not ready; `drv_watch` keeps its
size. A driver sees only the readiness the port reported for each entry, so a `DRV_WATCH_BOTH` entry can come
back read-only or write-only, and a pipe at end of file or an exited child can report `DRV_WATCH_HANGUP`. The port sets `DRV_WATCH_HANGUP` for a hangup or an error (a closed or invalid descriptor included) whatever the interest, with or without `DRV_WATCH_READ`; a driver that sees it must read to end of file or stop reporting the descriptor, because a hung-up descriptor makes every later wait return at once.

The loop asks every reporting driver in array order at the wait point in a turn, right before the last driver's
turn. Each driver's room in the shared table of `DRVLOOP_WATCHES` 32 entries is its declared `watch_max`, fixed at
init; the loop packs the entries collected into the dense prefix the wait port receives and records the driver's
slice in `watch_offset` and `watch_count`. `report` writes at most `capacity` (`watch_max`) entries and returns its
count. A count above its `watch_max` fails safe for that driver: the loop keeps the entries that fit in its room,
waits 0 ms in that turn, and increments the counter `drvloop.watch_overflows`. The loop clears `ready` on the
collected entries and, if at least one was reported, calls the wait port once:

| Field | Meaning |
|---|---|
| `drvloop_config.wait.context` | the port's context, passed back unchanged |
| `drvloop_config.wait.ops->wait` | `void (*)(void *context, drv_watch *watches, uint32_t count, uint32_t timeout_ms)`: waits once over the entries for at most `timeout_ms` and sets each ready mask from `DRV_WATCH_READ`, `DRV_WATCH_WRITE` and `DRV_WATCH_HANGUP` |

The wait port is optional as a whole (`{NULL, NULL}`): `drvloop_init` refuses a driver with `report` when the
config has no wait port and refuses a wait port with a context but no function. The loop never calls `poll`
itself: the wait port does, so production supplies a real `poll` adapter and the simulation and the tests supply
scripted stand-ins; the loop knows only the integer, the interest, the ready mask and the count. The timeout is
`drvloop_wait_ms(loop)` read at that moment: the least driver `idle_ms`, capped at `DRVLOOP_WAIT_MAX_MS` 1,000, and
0 while work is left or a host inbox holds input, so every driver's deadline still bounds the wait. When at least
one entry was reported the last driver gets `wait_ms` 0 because the wait has already happened; when none was
reported the wait port is not called and the turn is exactly the turn without a wait set. A driver learns which
of its own entries are ready in its next turn through `drv_turn.watches` and `watch_count`, as `ready` masks; it
never sees another driver's entries. The slices are overwritten at the next wait point, after every driver but
the last has already turned; the last driver reads the slice just collected before its own turn.

The simulation keeps the same seed and the same run: its wait port is scripted, marks entries ready at virtual
times, and advances the fixture's monotonic clock to the earlier of the timeout and the next readiness of an entry
it was given, so each wait returns at the same virtual instant every run. The proof that an idle wait does not
spin is the timeout the loop passes (`drvloop_wait_ms(loop)`, the least `idle_ms`) and the elapsed virtual time of
the turn; the test port counts waits returning before their timeout with no entry ready, which is 0 while idle,
and its spurious-wake mode shows that count rises when a port returns early with nothing ready. The real `poll`
adapter does the same against the operating system.

Part two (not built here): the socket driver's waits (`plis_wait_some`, `plis_wait_conn` in
`lib/io/posix_listen`) join the set through `report`; the root wires a real `poll` adapter as the wait port in its
composition root; `hostsim` wires its simulated network as the wait port. Interim cost: in an app with a reporting
driver, the socket driver is not yet in the set, so it is served only when the loop's wait returns (its turn
follows the wait with `wait_ms` 0); no deployed app has such a driver, because every driver today reports none.

## Bindings

| Table | Row | Meaning |
|---|---|---|
| `drivers` | `drv {self, ops, inlet, watch_max}` with `const drv_ops *ops` (`drv_ops {take, idle_ms, turn, busy, report, rests, calm}`) | at most `DRVLOOP_DRIVERS` (16); `ops` and its `take`, `idle_ms`, `turn`, `busy` required; `report`, `rests`, `calm` optional (NULL: no descriptors, `watch_max` 0); `watch_max` is the most entries the driver reports |
| `bindings` | `drv_binding {system, kind, driver}` | an outlet of `system` (index, 0-based, as `evhost_delivery.system`) with `head.kind == kind` goes to `drivers[driver]`; at most `DRVLOOP_BINDINGS` (192); `rt.step_refused` is kind 0; one row given twice is refused; several drivers may share one (system, kind) and take it in row order |

`drvloop_init` copies the two tables and returns false (and leaves the loop zeroed, so every call answers as
uninitialised) for: a NULL loop or config, a NULL host, a monotonic port without its function, a count above
its capacity, a NULL table with a non-zero count, a driver missing a function, a binding to a driver index at or
past `driver_count`, a system at or past `EV_MAX_SYSTEMS`, a binding row given twice, a driver with a `report`
function when the config has no wait port, a wait port with a context and no function, a driver with `watch_max`
above 0 and no `report`, a declared watch maximum total above `DRVLOOP_WATCHES`. The loop is
initialised before `evhost_open`, because the open's redelivery already calls `drvloop_deliver`. The loop reads no
clock but the monotonic port of `away_ms` (`drvloop_config` has no wall clock).

`drvloop_deliver(outlet, delivery)` is the root's `evhost_outlet.deliver`, with the loop as `outlet->context`; a root with
an outlet of its own calls `drvloop_take(loop, delivery)`:

| Case | Result |
|---|---|
| NULL context or delivery, an uninitialised loop, `system` at or past `EV_MAX_SYSTEMS` | false (the host closes, `EVHOST_OUTLET`) |
| `head.seq` not above the last seq this loop delivered for the system | true, no driver called (a duplicate within one run, `again` or not) |
| any other delivery | first the held input of slot 0 is offered again (room a step just made goes to the clock before a `take` can push), then the rows below |
| no binding for (system, kind) | true: nobody takes it, the host stays open, and the seq counts as delivered. The root refuses to start with an outlet other than `rt.step_refused` that has no binding (`host.md` 7.2 step 4), so in a running server only an unbound `rt.step_refused` comes here |
| every bound `take` true | true; the seq is now the system's last delivered |
| a `take` false | false at once (later bound drivers are not called); the seq is not remembered, so a reopen by the same loop offers it again; the host closes with `EVHOST_OUTLET` and the next `drvloop_turn` stops with `DRVLOOP_HOST` |

The `again` flag reaches every driver exactly as the host set it. "One run" is one `drvloop_init`: after a
process restart the new loop delivers the redelivered group with `again` true; a host reopened in the same process
by the same loop drops what that loop already delivered.

## What a driver implements and may assume

- `take(self, delivery)`: called inside the host's delivery, possibly during `evhost_open`. It may push (through its
  inlet); it may not call `evhost_run`, and `evhost_close` does nothing there. Return false only for a failure the
  host must stop for. A delivery with `again` true is an effect request that may already have been acted on by a
  dead process: **it is never performed** (D23); the HTTPS driver pushes its unknown-outcome answer, the others
  drop it.
- `idle_ms(self)`: how long it can wait before it needs a turn.
- `report(self, watches, capacity)` (optional, NULL by default): write the descriptors for this wait, each with its
  read/write/both interest and `ready` 0, at most `capacity` of them, and return the count (a count above
  `capacity` keeps what fits, makes the loop wait 0 ms in that turn and increments `drvloop.watch_overflows`).
  The driver declares `watch_max` with `report` as the most entries it can report. The loop ignores the descriptor's
  meaning.
- `turn(self, turn)`: call `drv_inlet_retry` first and do nothing new while `drv_inlet_holding` is true (D22); only
  the last driver may block, and at most `turn->wait_ms`, which is 0 while the previous turn left work and when the
  loop waited in the wait set. Read `turn->watches` and `turn->watch_count` for its own entries' `ready` masks.
- `busy(self)`: true while it does work that must not overlap a new connection (J8).
- Its inlet: `drv_inlet {host, bytes, capacity}` filled by the driver (`last_rc`, one byte, keeps the `evhost_rc` of the last push or retry, for the root's report of a stop, ruling AX7), `bytes` at least its largest input.

What a driver may assume about the turn:

- Slot 0 turns before any other driver, and its held input is offered before any `take` of a delivery, so a
  driver can never keep the clock out of an inbox; the tick guarantee above holds whatever it pushes.
- A turn ends after at most one bounded run (64 steps and the call that crosses them); a driver gets a turn at
  least once per loop turn, and the last driver is told not to wait (`wait_ms` 0) while work is left and after a
  wait set was waited. A reporting driver sees only its own slice of the last wait set in `watches` and
  `watch_count`, with the `ready` masks the port set; a driver that reported none sees NULL and 0.
- `indoors` true (`drvloop_indoors`): nothing may leave the house, so a driver begins no call to another machine. During an exchange of the
  application the new one runs so until its start is settled; what it wrote before may still be cut off, a call could not be.
- `low_space` true means its pushes are refused for space (`FULL`) until a turn reports it false: hold, start no new
  work, drop nothing. It is set in the turn in which the reading fell below `P`, also when nothing was queued.
- An inbox of one input that takes `clock.tick` is taken by the clock slot's tick at every turn that has one due; a
  held input of such a system goes in at a turn with no tick due. A driver that holds an input there should report
  `idle_ms` 0, or the system should declare at least two inputs.

| `drv_inlet_push` result | When |
|---|---|
| `DRV_PUSHED` | `evhost_push` was `OK` |
| `DRV_HELD` | `FULL`: the input is copied into `bytes` and pushed again by `drv_inlet_retry` |
| `DRV_STOPPED` | any other result, an input larger than `capacity` on `FULL`, a NULL input, or a push while one is held: a defect. The inlet stops the host (`evhost_stop`, nothing inside a delivery); the loop closes it when the driver's turn has ended and stops. What the close writes is delivered then, not inside the push. Who pushes outside a turn closes the host itself or leaves it to the next `drvloop_turn` |

`drv_inlet_give` and `drv_inlet_give_again` do what `drv_inlet_push` and `drv_inlet_retry` do and give nothing back, for a driver that has
nothing to do after them: the inlet itself says whether it holds the input (`drv_inlet_holding`), and after a refusal the host is stopped.

`drv_inlet_retry`: `DRV_PUSHED` when nothing is held or the held input went in, `DRV_HELD` while it is still
`FULL`, `DRV_STOPPED` (the input stays held, the host is stopped) for anything else. A NULL inlet or one without a
host is `DRV_STOPPED` with nothing closed.

A driver may assume an outlet it gets is stored and synced. It may **not** assume that an answer it pushes survives:
an answer is in memory until its step's group commits, and it is lost if the process dies after a later group
committed (`runtime.md` 9.3, ruling V1). The module that waits settles every wait at `rt.started` and at a due time
counted in ticks (D37, `host.md` 6.7); no driver pushes an answer twice.

## Result codes

| Code | Meaning | Later turns |
|---|---|---|
| `DRVLOOP_OK` | drivers turned, the host ran until `EVHOST_IDLE` or the bound (`work_left`), and free space is at or above `P` | normal; at once while `work_left` |
| `DRVLOOP_ARG` | NULL or uninitialised loop | `DRVLOOP_ARG` |
| `DRVLOOP_HOST` | the host was closed, or `evhost_run` returned a stop (`host_rc`: `EVHOST_OUTLET` for a refusing driver, `EVHOST_IO`, `EVHOST_NO_SPACE`, `EVHOST_REFUSALS`, ...) | `DRVLOOP_HOST`, nothing done |
| `DRVLOOP_DRIVER` | the host stopped on a driver's defect (`host_rc` `EVHOST_NOT_INPUT`, `EVHOST_INVALID` or `EVHOST_ARG`, such as a push of the clock driver into a kind its system does not declare); the host is closed | `DRVLOOP_DRIVER`, nothing done |
| `DRVLOOP_LOW_SPACE` | `evhost_run` said `EVHOST_LOW_SPACE`, or the host's last reading is below the push mark `P`: an alert, not a failure (D34, 7.2 item 8) | normal; drivers see `low_space` |

A stopped loop is re-initialised with `drvloop_init` before the host is opened again.

## Capacities

| Capacity | Value | At the limit | One past |
|---|---|---|---|
| drivers | 16 | accepted | `drvloop_init` false |
| bindings | 192 | accepted | `drvloop_init` false |
| systems | `EV_MAX_SYSTEMS` (16) | system 15 accepted | binding refused at init; delivery refused (false) |
| wait entries | `DRVLOOP_WATCHES` (32), sum of drivers' declared `watch_max` | declared total 32 accepted; a driver reporting its declared maximum accepted | declared total 33: `drvloop_init` false; a driver reporting above its declared `watch_max`: loop keeps its room, waits 0, increments `drvloop.watch_overflows` |
| steps of one turn | 64 (`DRVLOOP_RUN_STEPS`) | the run stops after the call that reaches it | at most `group_steps - 1` more |

Static memory: `drv_watch` is 8 bytes and `drv_turn` lives on the stack, with no static cost. The wait-set table is
32 * 8 = 256 bytes in `drvloop.watches`, the per-driver slice arrays are `watch_offset[16]` +
`watch_count[16]` = 128 bytes, the overflow counter is 4 bytes plus padding, and the wait port in
`drvloop_config` is 16 bytes. The slow port is 16 bytes and `slow_said_ms[16]` 128 bytes of `drvloop`. `drv` holds `self`, `const drv_ops *ops`, `inlet` and `watch_max` (32 bytes on 64-bit, including 4 bytes of trailing padding); the function pointers live in each driver's `static const drv_ops` table instead of being copied into `drvloop.drivers[16]` and `root_wiring.drivers[16]`.

Functions: `turn(self, turn)` and the other port functions have at most two parameters; no function of the module
has more than four.

## Tests

`drvloop_init_test` (capacities and refusals), `drvloop_inlet_test` (push, hold, retry, defects),
`drvloop_stop_test` (what a stop writes, in a turn, between turns, inside a delivery), `drvloop_deliver_test` (bindings, duplicates, refusals), `drvloop_again_test` (the flag after a crash with
`SIMFS_FAULT_DIE` and a reopen, at every crash point of a turn), `drvloop_turn_test` (order, wait, away, accept,
starts, the run until idle, stops, a byte-identical file from the same inputs), `drvloop_space_test` (low space in
one turn, held inputs in order, no wait of 0 while an input is held or queued),
`drvloop_slow_test` (50 ms is silent and 51 is told, once in 60,000 ms for each driver, a given wait does not count, a clock
that goes back, no port, the same event file with and without the port),
`drvloop_first_test` (slot 0 turns first, its held input offered before any `take`, another driver's not),
`drvloop_bound_test` (64 steps a turn, both spinning systems progress, 32-step fairness),
`drvloop_wait_test` (two reporting fake drivers and a scripted wait port: the least timeout and elapsed time
while idle, a spurious wake raising the early-return count, each woken only by its own entry with read and write
ready masks including write-only on a both entry, declarations at the capacity and one past, reporting past a
declaration, the `drvloop_init`
refusals, and no port call at all for today's drivers with the last driver's exact `wait_ms` unchanged), and the
fuzz target
`drvloop_fuzz` (a first driver with an inlet that holds an input is in its model: at no `take` does it hold while its inbox has room; random clock steps forward and back, scripted pushes, a flooding driver, a spinning outlet, low-space
episodes, crashes and reopens, deliveries with extreme fields; after every turn: a declared result, at most
`63 + group_steps` steps, `work_left` and `low_space` as the result says; at the end: every outlet reached exactly
its bound drivers once, and the loop drains to `EVHOST_IDLE` with every ask of `calm` taken; each driver's floods and
spins share a budget of 128 per input, which keeps its delivery records within their 512; the fuzz opens its host
with `check_states` off, the host's own per-step digest, which every other test of this module keeps on and which
was 85% of an input's time). The loop's tick tests (`drvloop_tick_test`, `drvloop_tick_limits_test`,
`drvloop_missed_test`, the three flood tests and `drvloop_long_test`) went with its tick part (P724); the clock
driver's own tests cover ticks. They run on the real host over `lib/sim/simfs` with the fixture application of
`tests/fixture_app.c`: `tock` declares `clock.tick` and has three outlets (one bound to each fake driver, one to
none), `calm` has two outlets and no tick, `echo` has only `clock.tick` and an inbox of two, `lone` has
`clock.tick`, an ask and one outlet with an inbox of one input (the smallest the plan allows); the loop pushes no
ticks into them now, the kinds stay as inputs. A fake driver can flood a system in its turn and push again in every
`take` of its outlet (a spinning outlet), and `tests/fixture_watch.c` checks the step bound at every turn.
