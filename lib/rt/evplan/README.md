# evplan: the plan of an application

`evplan` turns a checked application declaration (`lib/rt/evdecl`) into the lookup tables the step engine, the
links, the host, replay and the test bench run on: per system and kind, the handlers, folds and route targets in
their fixed order and the kind's flags; per module instance, its view (reads, relocated slots, system number,
scope base); the selector states; and the static bound of every step. It is the only door to a host, a replay
or a bench, so it runs the wiring checks (`evreach_check`, which runs `evwire_check` first), its own four rules
and findings 23 to 25 of `plan/wave5/runtime.md` section 7.1. `evplan.h` is a copy of section 3.7
plus the mark `EVPLAN_HOST_ONLY`.

The module is pure: no writable data, no I/O, no allocation, no recursion. Every table is a typed array the
caller declares and passes in `evplan_args.tables`; selector states are the typed objects the system declarations
own, touched only by `memset` and a byte copy. The declaration is untrusted: every list is bounded by its count
and its `evdecl.h` cap, every index is checked before use, every sum is 64-bit and saturating.

## What the plan holds

| Table | Rows | Order |
|---|---|---|
| `evplan_kind` | one per entry of every catalog of every system: `rt`, the subsystem catalogs, the foreign catalog | system by system; inside a system by scope (0, 1 to 5, 15), so row order is kind order. `first_kind[scope]` and `scope_entries[scope]` of `evplan_system` locate a kind in O(1) |
| `evplan_ref` | one per handler row and fold row per kind it resolves to (primary and every further bind of a slot), and one per route | per kind contiguous, kind rows in order: its handler references (instance order), then its fold references (selector order), then its targets (route order). `handlers`, `folds`, `targets` are the first index of each run |
| `evplan_instance` | one per instance | system by system; inside a system subsystems in declaration order with their instances in order, then the system-scope instances (`number`) |

- A handler reference is `{instance number, handler row, EVPLAN_NONE, EVPLAN_NONE}`; a fold reference
  `{instance number, fold row, selector number, EVPLAN_NONE}`, the selector numbered across the system (instance
  order, then selector order), as `evplan_state` and `evplan_selector_named` number it; a target `{EVPLAN_NONE,
  EVPLAN_NONE, EVPLAN_NONE, route index}`. A target of a kind is a route out of the system of that kind.
- Flags: `EVPLAN_INPUT` for a declared input and every host-only kind; `EVPLAN_HOST_ONLY` beside it for a kind of the
  list below; `EVPLAN_ROUTED_IN` for the `into_kind` of a route
  into the system; `EVPLAN_OUTLET` for a declared outlet and `rt.step_refused`; `EVPLAN_EMITTED` for the primary
  kind of an emit row of an instance of the system after relocation (a further bind of an emit slot is not marked).
- An instance: `module`, `state`, `initial`, `system` (index), `subsystem` (index, `EVPLAN_NONE` at system scope),
  `scope` (its catalog's scope, 0 at system scope), `number`, `first_selector`, `slots` (the primary kind of each
  slot, section 6.1: first bind, else own catalog, else foreign catalog; `EV_NO_KIND` past the module's slots or
  for an inert open slot), `reads` (state object plus selector offset and size, resolved in the reader's subsystem
  first, then among system-scope selectors; a system-scope reader among system-scope selectors only), and `view`
  pointing at `reads` and `slots`, with `system = index + 1`, `base = scope × 4096`, tail, blob and host cleared.
- `evplan_system`: the kind layout above, `first_instance`, `instance_count`, `selector_count`, `step_bytes` and
  `largest_input` = the largest `8 + round8(fixed + tail max)` over the declared inputs (0 without inputs).

## Kinds that only the host writes

The host writes some records of its own at each start. `HOST_ONLY_KINDS` in `src/evplan_tables.c` lists their kinds;
it has two rows, `rt.started` and `rt.version`. Every row gets `EVPLAN_INPUT` and `EVPLAN_HOST_ONLY`: the kind starts a
step, and `evinbox_push` refuses it from a driver. `evhost` asks for the mark in its push and its wait list, not for a
name, so a new row needs no change there.

A new row needs three things:

- an entry in the runtime catalog (`ev_rt_catalog` in `lib/rt/evdecl`); without it no plan builds (`EVPLAN_MEMORY`),
- a row in `HOST_ONLY_KINDS`,
- a record that together with a refusal fits into the smallest step: at most 96 bytes with its head, the size of a
  routed refusal. In strict mode no step is below 96 + 80 bytes (finding 24), so a larger record would refuse
  systems that pass today. What the handlers of the kind emit comes on top and is counted by the same finding.

## Memory that `evplan_need` accounts for

`kinds` = Σ over systems of (2 + Σ subsystem catalog entries + foreign entries); `refs` = Σ over instances of
(Σ handler rows + Σ fold rows) of the kinds each row resolves to (1 for an absolute kind; for a slot the number of
its binds, or 1 when it has none and resolves) plus the route count; `instances` = Σ instances. A build writes
exactly `kinds` rows, `refs` references and `instances` instances from the start of each table and nothing past
them (tests surround each table with guard elements, for five applications). The demo needs 15, 15 and 4.
`evplan_need` is false for a NULL application or counts, a list NULL with a count, a NULL system, subsystem
catalog or instance module, or any count above its `evdecl.h` cap (so the walk is bounded); `evplan_build` then
reports the wiring finding that refuses the same declaration.

Every table must be 8-aligned (`evplan_ref` itself only needs 2); a table that is not is `EVPLAN_ARG`.

## The build, its checks and their results, in order

1. `EVPLAN_ARG`: NULL plan, args or application; a NULL table with a non-zero capacity; a table not 8-aligned.
   The report is cleared on every call and `plan->built` is false until the end.
2. `EVPLAN_MEMORY`: a capacity below `evplan_need`.
3. `EVPLAN_WIRING`: `evreach_check` in the given mode (it runs `evwire_check` first); the report is theirs,
   unchanged. `evwire_check` is not called a second time.
4. `EVPLAN_STATE_SHARED` (`state-shared`, both modes): two instances anywhere in the application whose
   `[state, state + state_bytes)` ranges overlap, compared as `uintptr_t` ranges, later instance against every
   earlier one in (system, number) order; instances with no state are skipped. Report: `finding` `EVWIRE_OK`,
   `system`, `subsystem`, `instance` the later instance's place, `other` the earlier instance's number, `kind` the
   earlier instance's system, `bytes` the overlap. Then, in instance order, each instance's `initial` range
   `[initial, initial + state_bytes)` against every state of the application, its own included: an overlap is the
   same result with `system`, `subsystem`, `instance` the instance whose `initial` overlaps, `kind` and `other` the
   system and number of the instance whose state it overlaps, `bytes` the overlap and `limit` 1. Two instances may
   share one `initial` object (it is only read). Nothing is written to a table or a state.
5. The plan and every row are cleared as a whole, gaps between fields included, because `evstep` guards them as raw bytes. The tables are filled: kinds, instances and views, flags, references (count, offsets, place).
6. Strict mode only, in this order, each report with `finding` `EVWIRE_OK`:
   `EVPLAN_ROUTED_UNREAD` (`routed-without-reader`): a kind with `EVPLAN_ROUTED_IN`, an entry not
   `EV_RECORDED_ONLY`, no handler, no fold and no `EVPLAN_OUTLET`; walk systems, then kind rows; `other` the first
   route into it. `EVPLAN_ROUTE_UNFED` (`route-without-source`): a route whose `from_kind` has neither
   `EVPLAN_INPUT` nor `EVPLAN_EMITTED` in `from`; walk routes; `system` `from`, `other` the route.
   `EVPLAN_FOREIGN_INPUT` (`foreign-input-without-route`): an input of scope 15 without a target; walk systems,
   then inputs; `other` the input index.
7. Finding 23 `cascade-cycle` (both modes), then in strict mode finding 24 `step-budget-exceeded` for every system,
   then finding 25 `inbox-too-small` for every system, all as `EVPLAN_WIRING`.
8. Every state gets its `initial` object, or zeroes; `built` becomes true; `EVPLAN_OK`.

A failed build leaves `built` false and every accessor returns NULL, 0 or `EVPLAN_NONE`.

## Another version of one system beside the running one

`evplan_build_beside` is `evplan_build` without its last step: no state is written, so the plan of a new version can be built while
the one in use goes on. `evplan_can_carry(from, into, system, misfit)` says whether every instance of `system` in `into` can take the
state of its partner in `from`: the same number of instances, each in the same subsystem with the same module name, states that share
no memory, and for every selector with folds a selector of the same name with the same size, the same `mark`, the same first content (`initial`, or
zeroes) and the same number of folds on each kind. A selector without folds is constant and always fits; one that is gone is left behind. `misfit` names the first
instance and selector that do not fit. `evplan_carry` resets the states of `system` in `into` to their `initial` and copies the bytes
of each selector with folds, found by its name. Neither can see what a fold does with a record: that is what `mark` is for.
`evplan_tables_meet` says whether two sets of tables share a byte, `evplan_memory_meets` the same of two pieces of memory, and
`evplan_stands_apart` says that no state of one plan shares memory with a state of the other. The tests
are those of `evhost_swap` and `evhost_beside_open` (`lib/rt/evhost`); `tests/evplan_shared_test.c` has the edges of `evplan_memory_meets`.

## The bound (sections 3.6 and 7.2)

`rec(k) = 48 + round8(fixed + tail max)` of the kind's entry. `C(k) = rec(k) + Σ over the handler references of k,
Σ over the emit rows (j, most) of that handler row, j relocated to its primary kind: most × C(j)`, all in 64 bits
with saturating sums and products, so the largest counts give `UINT64_MAX` and are refused, never wrapped. An emit row
that names `bytes` adds the smaller of that and `most × (C(j) - rec(j) + 48) + (bytes + 7 × most) / 8 × 8`: the payloads of
its records, padded, fit the bytes together, while the 48 bytes of a record and what each brings along count for every one.
A row without `bytes` adds what it always did. The
graph has an edge k → j for each such emit. It is solved without recursion in passes over the system's kind rows
(Kahn's order, from the sinks back): `pending` is the number of successors not yet solved and 0 when `bound`
holds `C(k)`; a pass solves every row whose successors are all solved. When a pass solves nothing and a row is
still pending, there is a cycle; the reported kind is found by walking from the first pending row to a pending
successor as many times as the system has rows, which ends on the cycle.

Start kinds and their bounds (`evplan_step_bound`): a declared input or a host-only kind (`routed` false) `C(k)`; a
kind with `EVPLAN_ROUTED_IN` (`routed` true) `C(k) + 16`, or `C(k) + 24` when its entry has no payload (`C(k)` starts at 48: the format 2 running form is `max(64 + round8(len), 72)`, a whole 72-byte reference); a routed `rt.step_refused` (`routed` true) 96 in a
system where no module handles kind 0, and `max(96, C(0) + 16)` in one where a module does (T516c, ruling AE5):
a module may handle the refusal routed back to it, and its handlers' cascade runs in that step, so the budget must
hold it; folds of kind 0 add nothing, so a system that only folds it keeps 96. Any other combination is 0.
Finding 24: a start bound + 80 above `step_bytes`, walking the kind rows (input bound, then routed bound) and then
the routed refusal; `kind` the start kind, `bytes` the bound, `limit` `step_bytes`.
Finding 25: `step_bytes` 0 or above `EV_MAX_STEP_BYTES`; with inputs, `inbox_bytes` below `largest_input` or above
`EV_MAX_INBOX_BYTES`, `inbox_inputs` 0 or above `EV_MAX_INBOX_INPUTS`; without inputs, `inbox_bytes` or
`inbox_inputs` not 0; `bytes` the value, `limit` the bound it broke. `step_bytes` 0 is caught by finding 24 first.

The demo (tests compute exactly these): kiosk `desk.ask` 96 + 72 + 56 + 104 = 328, `rt.started` 56 + 96 = 152,
routed `counts.added` 72 + 72 + 16 = 160, `counts.refused` 64 + 72 + 16 = 152, `roll.present` 96 + 16 = 112,
refusal 96; tally routed `counts.add` 104 + 72 + 64 + 16 = 256, `rt.started` 152, refusal 96. Each plus 80 fits
1,024. The kiosk's largest input is 56. No demo module handles kind 0 yet, so both refusal bounds are 96; a desk
handler of kind 0 that emits one `desk.answer` makes kiosk's 80 + 72 + 16 = 168 and leaves tally's 96.

## Termination

No walk follows an edge without a bound. With S = 16 systems, N = 108 instances per system, K = 3 + 6 × 4,095
kind rows per system, W = 64 handler rows + 8 × 64 fold rows per instance, 65 kinds per row and R = 512 routes:

| Walk | Bound |
|---|---|
| `evplan_need` | S × N × (64 slots × (64 binds + 2 × 4,095 entries) + W × 65 × 64 binds) |
| `state-shared` | (S × N)² / 2 pairs, each seat found in at most 5 subsystems |
| kinds, flags | S × K rows; S × (2 × 256 + N × 64 × 16 + R) marks |
| instances and reads | S × N × 16 reads × N × 8 selectors × 48 bytes |
| references | 2 × S × N × W × 65, plus S × K offsets |
| link rules | S × K × R + R + S × 256 |
| bound | per system at most K + 1 passes, each over K rows and their N × 64 × 20 emits; the cycle walk K steps |
| budget, inbox | S × K |
| `evplan_can_carry` | N² pairs of states, plus N × 8 selectors × (8 names + K rows with their folds) |
| accessors | `evplan_selector_named`, `evplan_state`, `evplan_clear_states`: N × 8 selectors × 48 bytes |

## Choices where the contract leaves room

- Kind rows are in scope order (0, 1 to 5, 15), which equals kind order; fold references name the selector by
  its number across the system.
- `evplan_need` is also false above the `evdecl.h` caps; the build then returns the wiring finding.
- The routed refusal (its bound + 80) is checked against every system's budget, whether or not a route leaves it.
- Kind 0 is never emitted (finding 13), so it has no edge into it and cannot be on a cascade cycle; its bound is
  solved with the other kind rows.
- A state is reset 4,096 bytes at a time, and a part that already holds what it should is not written: a large state
  that is mostly empty then costs no memory for the parts nobody has used.
- `initial` is copied with `memmove`, which stays; an `initial` that overlaps any state, its own included, is now
  refused by `state-shared` (check 4), so the overlap case never reaches the copy.
- A fault that the wiring checks should have made impossible (a row whose kind has no kind row, a table index past
  its capacity) is `EVPLAN_MEMORY`; no test reaches it through the header.

## Tests

`tests/fixtures_*.c` copy the fixture applications of `lib/rt/evreach` (`demo`, `fleet`, `ledger`) and add `wide`
(a slot bound to two kinds of two subsystems, an open emit slot bound twice, initial content), `chain` (nine kinds
each emitting 64 of the next with 65,496-byte tails, the saturating bound) and catalogs with a recorded-only
foreign entry; `evplan_bound_test.c` adds a bank catalog with a 1,000-byte recorded-only record for a handler of kind 0. `tests/kit.c` deep-copies an application so a test changes one detail; `tests/box.c` builds into
tables sized by `evplan_need` with guard elements on both sides. `evplan_build_fuzz` mutates rows, emits, routes,
inputs, sizes, states and binds of four fixtures and checks, in both modes, the guards, that a wiring refusal is
returned unchanged, that a result is repeatable, that only `rt.started` and `rt.version` are host only, and on success the reference counts and every reference.
