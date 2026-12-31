# trade.system

The system declaration of `trade`, system 5 of the club application (feature plan R-5 to R-8). It is not a module.

| Part | Content |
|---|---|
| subsystems | `mix` (slot 1, `trade.mix`) with eleven instances: `mix.sales`, `mix.tally`, `mix.status`, `declare.rows`, `call_5`, `mix.sold` (F513), `mix.views` (F514), `mix.backfill` (F515), `mix.attend` (F516), `mix.scheme` (F522), `mix.free` |
| foreign catalog | `trade.foreign`: the known kinds routed in from Outside, Venue, Front and Money (F512) |
| inputs, outlets | the clock tick in, the clock wake out; `inbox_bytes` 4,096 for the one input |
| budgets | `step_bytes` 819,200 (`TRADE_STEP_BYTES`) |

F521 adds the `recipes` subsystem (slot 2, `trade.recipes`): `recipes.keep`, `recipes.ask`, its own `declare` and
`call_5` instances, its clock tick (an input) and wake (an outlet), so `inbox_inputs` is 2. Each declare instance may send
its rows in one step, so Trade's largest bound is 526,048 and its `step_bytes` 532,480 (130 blocks of 4,096).

F522 adds `recipes.sold` as the recipes subsystem's fifth instance, its slot 0 bound to `mix.night_sold` (the only bind
between Trade's subsystems), with 822,416 bytes of state.

F524 adds the `supply` subsystem (slot 3, `trade.supply`): `supply.keep` (the `supply.book` selector, 3,326,240 bytes of
state), `supply.ask`, its own `declare` and `call_5` instances, its clock tick and wake, so `inbox_inputs` is 3. A third
declare instance sending its rows in one step makes Trade's largest bound 789,016, so `step_bytes` is 819,200 (200 blocks
of 4,096, room for the mix kinds still to come). `trade.foreign` gains `invoices.lines_set` (entry 21), routed in from
Money and folded by `supply.keep`.

F525 adds the report instances. `recipes.drained` is the recipes subsystem's sixth instance, its slot 0 bound to
`mix.night_sold` like `recipes.sold`'s; it emits `recipes.night_drained`, the first external kind of `trade.recipes`.
`supply` gains `supply.staff` (folding the staff and calendar kinds of `trade.foreign`), `supply.nights` (its slot 0 bound
to `recipes.night_drained`, the bind from `recipes` to `supply`) and `supply.report` (the three report tools), seven
instances in all. Trade's largest bound is 789,072 (790,056 with F522's `mix.scheme`); `step_bytes` stays 819,200.

F526 binds `supply.article_set` to slot 0 of `recipes.keep` and slot 1 of `recipes.drained`, the bind from `supply` to
`recipes`, so a product sold as it is bought drains itself. It is the first external kind of `trade.supply`.

`mix.free` is appended as the eleventh instance of `mix` (selector `mix.free`, 229,392 bytes, 1,024 nights). `mix.attend`
reads it and emits `mix.free_set` (at most 208 payload bytes). `declare_started_emits` is fixed, so `step_bytes` stays
819,200; `trade_states` grows by 229,392 bytes (from 13,305,576 to 13,534,968).

Trade is appended after Front, so an older build (from F500, forward reading) opens a file this build wrote and carries the
system forward as a future system. New instances go after the last one.

`tests/trade_system_test.c`: the declaration and budgets by value, the wiring check and the plan alone in bench and strict mode.

## Two forms: states apart from code and tables

The pattern is `systems/demo_tally/system/README.md`. `trade_rows.h` holds the tables, `trade_states.h` and `trade_states.c` the states: one struct,
`trade_memory`, the only writable data of the package. `trade_system.c` is the form that is linked into a program; `trade_file.c` has the same
rows with every `state` empty, for a host that gives the memory (`lib/rt/evgraft`). A new instance is a row in `trade_rows.h` and a member
in `trade_states.h`. There is no `simple_system` here: the file that a program opens is made by the application.

`tests/trade_file_test.c`: both forms have the same rows but for the states, and `evgraft_graft` takes the file form and starts each state as told.
