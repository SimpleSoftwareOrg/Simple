# lib/mod/stepguard: `stepguard.watch`

The runtime refuses a step that breaks a rule or a limit, and the program stops at the eighth refusal since its
start (`refusal_limit` of the host). This pure module says so before that. One instance per system: it sees the refused
steps of its whole system, whichever subsystem holds it. The host adds up the refusals of all systems.

| Part | Content |
|---|---|
| descriptor | `stepguard_module` (`stepguard.h`) |
| handles | `clock.tick` (slot 2), `rt.started` |
| emits | `stepguard.many` (slot 0), `stepguard.quiet` (slot 1), `clock.wake` (slot 3), at most one of each in a step |
| folds | `rt.step_refused`, `rt.started`, `clock.tick`, `clock.wake` and its own two events |
| selectors | `stepguard.rule` (constant, 8 bytes, from the instance's `initial`), `stepguard.counts` (680 bytes) |
| scratch | 680 bytes: the counts as the tick will leave them |

## Rules

- **Counted in a fold, reported in a handler.** No handler of the same system runs on its own `rt.step_refused`.
  A refusal routed back from another system (`cause` 0) is not counted: that system counts it.
- **Many.** At `rule.limit` refused steps in ten minutes it emits `stepguard.many` once. `limit` is 1 to 7;
  0 and everything above 7 count as 3.
- **Quiet.** After ten minutes without a refused step it emits `stepguard.quiet`, if it had reported, and is ready again.
- **Time is the seconds of the ticks** (`1 + missed`), never the wall clock. A refused step has age 0 at the first tick
  after it. Refused steps seen within one minute share a slot and leave the window with its first one, so a step
  leaves after 541 to 600 seconds. Time in which the program is down does not count.
- **A look every 60 seconds.** Every tick and every start asks for one `clock.wake`. This makes one tick and one wake a
  minute in an idle system. The clock driver also ticks a system one second after a refused step.
- **Eight kinds.** `counts.rows` holds, per handled kind, `total` and the latest reason, module and wanted kind. Every
  slot counts its refused steps per row too (`by_row`). The report names the row with the most refused steps in its own
  ten minutes, the first row when several are equal, and says in `of_kind` how many of the refused steps are its own. A
  ninth kind takes the row with the smallest `total` and goes on from that number; `borrowed` says how much of `total`
  is not its own. In the ten minutes it begins at 0.
- **Both reports name their system** (`system`, from 1), so that a reader of several systems keeps them apart.
- **`module` in a report is no key.** The number of a module may change between two builds, so no cause key is made of it.

## Limits

The module takes every `many` and `quiet` of its own kinds for its own. Reports that are routed in from other systems need
other kinds than those.

A report is lost with its step when another module breaks that same step; the next good tick or start makes it. If every
tick of a system is refused, the program stops first and the report comes with the next start. If the start is refused
too, nothing is reported.

A kind that lost its row to a ninth one and comes back has lost its count of the ten minutes. So with more than eight
kinds the report can name a kind that was refused in the ten minutes, but not most often, and `of_kind` can be too small.

## Tests

`stepguard_window_test`, `stepguard_quiet_test`, `stepguard_kinds_test` and `stepguard_look_test` run the module on the
bench beside a module that is refused on demand (`tests/guardbench.h`). `stepguard_fuzz` compares it with a model
that keeps every refused step, the numbers and the kind of each report included. `lib/sim/guardhost` runs it in a real host.
