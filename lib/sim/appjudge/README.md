# lib/sim/appjudge

Seven judges that fit every app. They look at a simulated host (`lib/sim/hostsim`) after a step and after a run, and
need to know nothing about the app. It allocates nothing; the caller brings one `appjudge` (about 300 KiB), which stays
for the whole run.

| Judge | Broken when | Limit |
|---|---|---|
| `never_quiet` | after a step the host is not calm in time, or its clock stands still | 600 s of its own time |
| `too_many_events` | one step stores more records | 2,000 |
| `busy_at_rest` | an hour without a person stores more records | 200 |
| `grows` | the same steps are repeated and the whole screen for a new visitor is longer after every round | 20 rounds |
| `other_replay` | replaying the stored records gives another record or another state | none |
| `other_after_restart` | after a stop or a crash a new visitor gets another screen, and no stored record can explain it | none |
| `no_end` | a call outside has no result after its time limit and the grace time, or a press caused nothing | 120 s |

An app changes a limit with one `appjudge_limit` in its table, for example
`{APPJUDGE_BUSY_AT_REST, 1000, "asks a queue every ten seconds"}`. `appjudge_init` refuses an empty reason, 0, the same
judge twice, and a limit for a judge without one.

`appjudge_row_of` gives the row of a judge: `state`, how often it `looked`, how often it was `broken`, the highest value
it saw (`most`), and the place of the `first` find. **`APPJUDGE_NEVER_LOOKED` is not fine**: this judge had nothing to
judge. `passed_over` counts what it saw but could not judge. For `other_after_restart`, `appjudge_reason_at` lists what
stood in the way, a part of the state or `call`, and how many pairs each cost: the first reason of a pair counts, up to
32 different ones. `why` is the last one.

## Use

1. **A step.** `appjudge_begin`, press, let the bytes arrive (`hostsim_run_for`, some milliseconds), then
   `appjudge_end`, which waits until the host is calm. Clients on the local socket are no part of that calm, so bytes
   that have not arrived are not waited for.
2. **A press.** After `appjudge_end`, `appjudge_press_at` lists the `ui.action` records of the step. Give one of them
   and the lines the person got to `appjudge_pressed`. Make one press per step: any other stored record of the step
   counts as its answer. No answer are the records of the clock and `ui.opened`, `ui.viewer`, `ui.action`
   and `ui.closed` of anybody.
3. **An hour.** `appjudge_rest`, without a person.
4. **Rounds.** `appjudge_rounds` with the first screen, then `appjudge_round` with the screen after every round.
5. **A restart.** Call `appjudge_visit`, get the screen of a new visitor, let the visitor leave, call `appjudge_screen`.
   Stop or crash the host and start it. Then the same again: `appjudge_visit`, the same visit in the same way,
   `appjudge_back`. The visitor may come over the local socket or over HTTP. `appjudge_screen` refuses an empty screen,
   and one without an `appjudge_visit` of its own. A new `appjudge_visit` without a restart begins again. Hand over
   screens only: an answer in which the edge refuses the visitor is none.
6. **The end.** `appjudge_stop` stops the host and remembers the states, `appjudge_replay` compares. After a crash only
   the records are compared, because nobody saw the last state.

`appjudge_end`, `_rest` and `_stop` return the code of `hostsim`. A process that ended by itself is not judged: look at
the code. The records of such a step are not counted, and its presses are passed over. When the app was started again
before `appjudge_end`, the records are counted, but the presses are still passed over. A call that got its result before
the end is still judged.

## Another screen after a restart

The same screen holds. Another screen is broken when a part of the state (a selector) changed although no stored record
touched it, or when no stored record can have changed any part between the first `appjudge_visit` and `appjudge_back`;
otherwise the pair is passed over.

A record touches the parts that fold it. It can have changed one that is not as it was at the call before, or that may
have changed and changed back in between; the calls are `appjudge_visit`, `appjudge_screen` and `appjudge_back`.

| Between the calls | Another screen is |
|---|---|
| a part is lost: it changed, and no record touched it since the call before | broken, also when a row below fits; `first.what` names the part |
| one visit, over the local socket or HTTP, that leaves every part as it was | broken |
| one tick, and every part is as before | broken |
| a visit that changes a part: over HTTP the edge counts, limits and remembers its requests | passed over |
| an app that counts its readers | passed over |
| two ticks that one part folds | passed over |
| something falls due while the visitor arrives, before the crash or after the start | passed over |
| another visitor at the same time, and a part folds visitors | passed over |
| a press, or a call under way at the crash | passed over |
| the app changes a part because it starts, with a fold of `rt.started` or with a record of its own | passed over |

So an app may reset at the start who is connected. An app that forgets by such a record what it should keep is not found
either: look at the reasons.

Over HTTP most different screens are passed over until the app says which parts no screen shows. One row for each in
`unseen`: `{"mcpserve.calls", "open requests, nobody is shown them"}`. `appjudge_init` refuses an unknown name and an
empty reason. A name holds for every system. The reasons tell the next row that is missing. `apps/demo` needs nine:
`mcpserve.calls`, `declare.progress`, `signin.keys`, `signin.limiter`, `signin.pace`, `outcall.calls`, `call.starts`,
`caller.emails` and `desk.roster`. **A row for a part that a screen does show makes wrong verdicts**, for example for
who is connected in an app that shows it. A part that is reset at the start needs a row only if no screen shows it.

- Without the second `appjudge_visit` the pair is passed over more often, never judged wrongly.
- `holds` says only that the screens were the same. When `passed_over` counts too, some were not.
- A screen that shows something no part of the state holds is reported: the time of day, a number of the connection.
  Leave it out of the text you hand over.

## A build with sanitizers

A find of a sanitizer ends the whole program, so no judge can say it. Run every simulated run as a process of its own.
It is a find when the process ends with another code than 0, or by a signal, and its error output holds
`ERROR: AddressSanitizer`, `ERROR: LeakSanitizer` or `runtime error:`. The first line of the report names the kind, the
first frame in a file of the app names the place. Such a run has no verdicts, so do not read its rows.

## Good to know

- It reads the event file through `hostsim_files`, only whole groups, because `hostsim_records` needs a stopped process.
- A call counts from `outcall.go`. One that still waits in the queue is not judged. The time limit is one of the wall
  clock, so a test that sets that clock moves it.
- An app that works off a long backlog, one second at a time, needs a higher limit for `never_quiet`.
- At most 64 presses in a step, 128 open calls, 2,048 selectors (`appjudge_init` refuses more). What does not fit is
  passed over.

| File | Checks |
|---|---|
| `tests/appjudge_rules_test.c` | a small app with one switch for each judge: quiet when off, only this judge when on |
| `tests/appjudge_limits_test.c` | every limit at its edge, reasons, a judge that never judged |
| `tests/appjudge_end_test.c` | what is an answer to a press, and when a call is late |
| `tests/appjudge_visit_test.c` | the rows of the table above, over the local socket or over HTTP |
| `tests/appjudge_states_test.c` | when a part of the state may have changed, two systems, parts that no screen shows |
| `tests/appjudge_life_test.c` | crashes at every file step, restarts, what falls due meanwhile, calls, large steps, replays that cannot be done |
| `tests/appjudge_fuzz.c` | random orders: no judge speaks but the one of the switch |
