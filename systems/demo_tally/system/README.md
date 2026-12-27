# tally.system

The system declaration of `tally`, the counting system of the demo application. Section 4.4 of
`plan/wave5/runtime.md` is the contract.

## One system in two forms: the pattern for every new system

`tally_system` can be linked into a program, and is written so that it can be made as one file of its own
(`docs/architecture.md` 3.4). Making the file needs `c_shared` of the gate (its issue 851); the version of the gate in this
repository does not have it yet. Both forms come from **one list of rows**:

| File | Library | What is in it |
|---|---|---|
| `tally_rows.h` | `:rows` | the `initial` contents, the instance table and the subsystem table. A `.c` file says with the constant `TALLY_LINKED` which form it is, and then includes it |
| `tally_states.h`, `tally_states.c` | `:states` | `tally_states`, one struct with the state of each instance, and the only writable data, `tally_memory` |
| `tally_system.c` | `:system` | the linked form: `TALLY_LINKED` is 1, each `state` is a member of `tally_memory` |
| `tally_file.c` | `:file` | the file form: `TALLY_LINKED` is 0, each `state` is `NULL`; the host gives the memory (`lib/rt/evgraft`) |
| `tally_export.c` | `:file` | `simple_system`, the one symbol that a file shows |

To do the same for another system: move the tables into `<name>_rows.h` and write `state_bytes` as `sizeof(<type>)`; put
the state objects into one struct in `<name>_states`; write the fields of the `ev_system` in `<name>_system.c` and again
in `<name>_file.c`; add `<name>_export.c`; take over `tests/tally_file_test.c`, which fails when the two forms differ in
anything but the states. No check needs an exception for it. A new system can begin with `:rows`, `:states` and `:system`,
and add the file form when it is to be released alone.

- `inputs`, `outlets`, `foreign`, `shared` and their counts are fields of the `ev_system`, so they stand in both `.c` files; their
  tables, and the `binds` of an instance, stand in `<name>_rows.h`. This system has none of them.
- `simple_system` has the same name in every system. So two `:file` libraries never go into one program or test.
- A state never goes back into the file of the rows. `c_shared` refuses a file with writable data; until it is here, only
  the reader of a change sees it.

`tally_served.c` still has its states beside its tables; it is only ever linked in.

## What a system declaration owns

- The state objects of the system, the only writable data it has: modules never own state, they are handed the
  object of their instance. Each instance has its own object (`state-shared` refuses any overlap, `initial` included).
- The `initial` content of an instance, a `const` object of the module's state type that the plan copies into the
  state when it is built or reset (an instance without `initial` starts from zero).
- The instance tables, the subsystem table and the `ev_system` itself, which `apps/demo/app` lists.

It is not a module: it has no handlers, no folds and no glue, and nothing depends on it but an application and its
own tests. `tally_system.h` declares only `extern const ev_system tally_system;`.

## The instances

| Subsystem | Instance (module) | State object | Initial content | Budget |
|---|---|---|---|---|
| `counts` (`counts_catalog`) | `counts.counter` | `tally_memory.counter` (`counter_state`, 520 bytes) | zero | `step_bytes` 1024 for the system |
| `counts` | `roll.call` (library `roll`) | `tally_memory.roll` (`roll_state`, 36 bytes) | `tally_roll_initial`, label `tally` (length 5) | same |

The system has no shared instances, no foreign catalog, no inputs other than its tick and no outlet other than its `clock.wake` (P751), so `inbox_bytes` and `inbox_inputs`
are 0. Its events reach the other systems through the routes of the application. `roll.present` of `roll.call` is
the slot the catalog lists as `COUNTS_ROLL_PRESENT`.

## Adding an instance

1. Add a member to `tally_states` in `tally_states.h`, and to `tally_rows.h` a `const` initial object when the module needs
   content other than zero.
2. Add a row to the instance table of its subsystem with `.module`, `.state = TALLY_LINKED ? &tally_memory.<member> : NULL`, `.state_bytes =
   sizeof(<type>)` (it must equal the module's `state_bytes`), and `.initial` when there is one. The subsystem's
   `instance_count` follows from the table.
3. Make sure the subsystem's catalog lists every entry the module handles, emits or folds (a library entry through its
   slot), and that module and selector names start with the subsystem's name or the library's.
4. Raise `step_bytes` only if the plan reports `step-budget-exceeded`; re-run the tests of this package, which check the
   state sizes, the initial content and the wiring in bench mode.

## Tests

`tests/tally_bench.c` builds the one-system application of `tally_system` (no routes) and its plan in a given mode.

| Test | Checks |
|---|---|
| `tally_instances_test` | names, tables, budgets, each instance's `state_bytes` against its module, the initial label |
| `tally_wiring_test` | bench mode: no finding (`evwire_check`, and `evplan_build` which runs `evreach_check` after it); strict mode: the first finding is `event-without-subscriber` for `counts.refused`, since the routes that carry it away belong to the application |
| `tally_file_test` | the rows of both forms are equal but for the states; `simple_system` is accepted by `evgraft_check_export`; a graft of the file form has the same plan (every kind with its counts, flags and bound), and one `counts.add` writes the same bytes through its handler and leaves the same states |
| `tally_plan_test` | the kinds, handler rows, fold rows and selectors counted from the descriptors, the slot of `roll.present` at `COUNTS_ROLL_PRESENT`, `roll.label` reading `tally` and the totals reading zero after the build and after a reset |

## The served system (`tally_served.c`, T563d)

`tally_served_system` is the declaration of host design 5.6 "Tally's system": name `tally`, beside `tally_system`, which
does not change. It has its own state objects, subsystem `counts` and the foreign catalog `tally_foreign`.

| Order | Instance (module) | Initial content |
|---|---|---|
| 0 | `counts.counter` | zero |
| 1 | `roll.call` | label `tally` |
| 2 | `call.unwrap_2` (`call_2_module`, `call_state`) | zero |
| 3 | `declare.rows` (`declare_state`) | the table `{counts_ask_rows, COUNTS_ASK_TOOLS}` (ruling AT1) and `own` {2, 1} |
| 4 | `counts.ask` | no state |
| 5 | `counts.view` | no state |
| 6 | `counts.members` | zero |

Input `clock.tick` (`COUNTS_CLOCK_TICK`), outlet `clock.wake` (`COUNTS_CLOCK_WAKE`, P751), `step_bytes` 524,288, `inbox_bytes` 4,096, `inbox_inputs` 2.
The `initial` table is built from the address constants `counts_ask_rows` and `COUNTS_ASK_TOOLS` that `counts_ask`
exports, since a static initializer cannot copy `counts_ask_table`.

| Test | Checks |
|---|---|
| `tally_served_test` | bench-mode build, the order and sizes of the instances, the declared budgets and input, the initial table against `counts_ask_table`, the merged `tally_system` unchanged |
| `tally_served_plan_test` | on a fixture of Front (system 1) and tally (system 2) with the two routes: `declare.rows`'s own address is {2, 1}, `call.unwrap_2`'s slots are the foreign request and `call.asked`, and the step bounds of the routed envelope and of `clock.tick` are below `step_bytes` |
