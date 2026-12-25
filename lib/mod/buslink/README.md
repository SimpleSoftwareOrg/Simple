# lib/mod/buslink: `buslink.take`

Takes events of systems on other machines into a system here: each one once, in order, and stored in the same step as the
note that it is here. A pure module; the frames and the connection belong to a driver.

| Part | Content |
|---|---|
| descriptor | `buslink_module` (`buslink.h`) |
| handles | `buslink.arrived` (slot 0) |
| emits | `buslink.hole` (slot 1), `buslink.refused` (slot 2), or the event itself through one of the open slots 3 to 18; at most one of them in a step |
| folds | `buslink.arrived` |
| selector | `buslink.ways` (2,048 bytes): the table of the application and the last number of each way |

A **way** is a list and a system there. `buslink.peer` is not touched by this module: another module of the system decides
what to do while the other side is away.

## What happens with an arrived event

The first row that fits counts. `last` is the last number of the way, 0 for a new one.

| Condition | Answer | `last` |
|---|---|---|
| `seq` is not higher than `last` | nothing | stays |
| the way is not known and has no place | `refused`, reason 3 | is not kept |
| `before` is not `last` | `hole`, once until the way goes on | stays |
| no row for list, system and kind | `refused`, reason 1 | `seq` |
| the length does not fit the row | `refused`, reason 2 | `seq` |
| no open slot has the kind of the row | `refused`, reason 4 | `seq` |
| otherwise | the same bytes, under the kind of the row | `seq` |

- A hole stops only its own way. It is closed by the missing event; the ones after it have to be sent again, nothing is kept
  for them.
- A way begins with the event whose `before` is 0.
- The event given on has the time of here. Its `cause` is the number of the `arrived` record, which has its full name and its
  time there.
- `writer` is not compared: the numbers of a list go on when its writer changes.
- `cluster` is stored but not compared. When a list is begun again by hand with a new cluster number, it may give
  numbers up to `last` to other events. They are taken as old here and are not given on. There is no rule for this yet.
- The arrived record is stored each time, also when it changes nothing.

## How an application uses it

1. The catalog of the subsystem lists `buslink_library`, and `buslink.arrived` is an input of the system.
2. Each kind that events become here is bound to an open slot of its own: `{.slot = BUSLINK_FIRST_SLOT, .kind = ...}`. Only the
   first kind of a slot is used, so one instance has at most 16 such kinds; several rows may name the same one.
3. `initial` is a `buslink_state` with the rows of the table: list, system and kind there, `into` as the kind here, and
   the sizes of its entry (fixed part, largest tail, one record of the tail or 0). 64 rows, 32 ways.
4. A test of the application calls `buslink_table_check(&application)`. It names the first row that is wrong, for example
   one whose largest event is above 65,448 bytes and would not fit into `arrived`. `evplan_build` does not know this rule.
5. Something consumes `buslink.refused`, or the strict plan is refused: it must be seen by somebody.

The step budget must hold the arrived record and one event of each bound kind, because the plan adds them up.

**The driver checks the layout and the values of each event before it becomes an input.** The module knows sizes only. An event
with a wrong field inside breaks the step: it is refused by the host, not by this module, and counts to its limit of refusals.
So a row should name only entries whose codes may go to 255. The reader shows an unknown code as not known, never as good.

A program that starts folds its log with its present table. A way of the table always has a place; one without a row keeps a
place only while no way of the table needs it.

## Tests

`buslink_way_test` and `buslink_refused_test` run the table above on the bench. `buslink_step_test` runs a real host on a
simulated disk, ends it at every file step, sends everything again and reads the event file; it also builds the strict plan. `buslink_fuzz`
compares any order of numbers on four ways with a model.
