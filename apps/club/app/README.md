# club.app

The declaration of the club application (`plan/wave5/port.md` 4.8; T605f, then T616c and T634c, then T650c and T676c): Venue,
Money, Outside and Front, the 129 routes between them, the twelve tool tables and the root bindings, in the form of the served demo
application (`apps/demo/app`, `demo_served*.c`). `club_app.c` holds the routes and the root bindings; `club_check.c`
the start check over the tool tables; `club_application.c` the systems; `club_host.c` the template `evhost_config`. `club_app.h` declares them, the plan sizes and
`club_list`.

**State (T650c batch, blocked):** the root refuses the three Outside HTTPS bindings at start (`the binding 2 4107 does not fit the
application`): `lib/drv/root` (`root_wiring.c`, `wire_call` and `add_store`) wants `io.blob_part` and `io.blob_close` in the
calling subsystem's catalog, and `outside.icash`, `outside.d1` and `outside.viva` list only `io.blob_stored` (port D46, R2). Until
one of the two changes, `club_start_test`, `every_binding_fits_the_root` and every test that starts the club fail.

## Two forms

- **Linked** (`:app`): `club_application` and `club_host`, with the states of the systems and the memory of the host.
- **As a file** (`:file`): `club_file_host`, the same systems, routes and sizes without a state and without an address. The program that opens the file
  gives the memory. `club_file.c` lists the systems again, in the same order; `club_file_test` compares the two.

Both take the routes, bindings and tables from `:wires` and the sizes from `club_host_sizes.h`. A new system goes into both lists.

## Where new rows go (F502)

The existing systems, routes, bindings and tool tables stay byte-identical where they are, in their order. Each array
ends with fragments, one per owning system, included in a fixed order. These are the only places new rows go.

| Array | File | Fragments, in order |
|---|---|---|
| `club_systems` | `club_application.c` | `club_trade_systems.h`, `club_house_systems.h` (posting inline) |
| `club_routes` | `club_app.c` | `club_trade_routes.h`, `club_house_routes.h` (posting inline) |
| `club_bindings` | `club_app.c` | `club_trade_bindings.h`, `club_house_bindings.h` (posting inline) |
| `club_tables` | `club_check.c` | `club_trade_tables.h`, `club_house_tables.h` (posting inline) |

- `club_trade.h` and `club_house.h` are ordinary headers, included at the top of `club_app.c` and `club_check.c`. They
  hold the includes and the index enum (`CLUB_TRADE`, `CLUB_HOUSE`) that the owning system's rows need.
- A fragment holds only initializer rows (each ending in a comma) inside its include guard. It never holds a
  declaration or an include.
- Never insert a row between existing rows, and never move one: the route order is the order of every OPEN record,
  and `club_routes_test` pins it.
- A lane bumps the pinned counts it changes in its own PR: `CLUB_SYSTEMS`, `CLUB_ROUTES`, `CLUB_BINDINGS`,
  `CLUB_TABLES`, the plan sizes in `club_app.h`, and the pinned tests.
- The system index is the position in `club_systems`, so the fragments' order fixes the numbers: trade is index 4
  (system 5) and house is index 5 (system 6). House's system can land only after trade's.

Owners: `club_trade*.h` lanes B and C, `club_house*.h` lane D; everything else in this directory lane A.

## The shape lock (F501)

`tests/shape/` is the club's shape as text, one line per fact, in one file per system (`<number>-<system>.lock`), so that two
changes to different systems do not meet in one file. The judge reads the files joined in the order of their names.
`00-club.lock` holds `shape club`; the file of a system holds, in this order:
- the system (`system <number> <name>`);
- its catalogs (`catalog <system> <scope> <name> <entries>`);
- each route that comes from it, as a name tuple (`route <system> <catalog> <index> <entry>`, once for the source kind and once for the
  target kind);
- each backfill route again (`backfill <system> <catalog> <index> <entry> ...`, same tuple), after the routes;
- each retired route, in the same form;
- each row of every declare table (`declare <system> <own system> <own slot> <tool|family|action|server|endpoint>
  <index> <name>`; an action is `<family> <name>`, an action whose name is empty is `retired`), found through every
  instance of `declare_module` in `club_application`. Lane B confirmed a row's index and name are persisted
  (`declare.row`, `endpoints.verdict`, `mcpserve.pending`), so a row inserted before others renumbers them one way.

`club_shape_test` judges `club_application` against it and fails when:

| Finding | When |
|---|---|
| `CLUB_SHAPE_USED_UP` | a declare row of the lock is gone (removed, or moved to another owner), or a row that was emptied has a name again. An index that was ever live is used up, also after a rollback or a revert: keep the row with an empty name (an endpoint cannot be emptied and stays as it is) and give a new tool the next free index. Judged first, and the label `oneway:ok` does not let it through |
| `CLUB_SHAPE_SYSTEMS` | a system of the lock is missing, renamed or moved (a missing one that declares rows is `USED_UP`) |
| `CLUB_SHAPE_CATALOG` | a catalog of the lock is missing, renamed, renumbered or has fewer entries (more is only stale). `evlink` cannot see this: a smaller build takes the file for a newer one's |
| `CLUB_SHAPE_UNSAFE` | a route the lock lacks, and does not list as retired, has a source kind that the lock already had (system, catalog, index below its count) and a target system the lock already had: an older build would refuse the file (`EVLINK_UNSAFE`, ruling CX) |
| `CLUB_SHAPE_UNSAFE` (rows) | a declare row of the lock is not in the build: a row was inserted before it or it was renamed. Only emptying a row's name in place (retiring it; any row except an endpoint) passes, as stale. `club_shape_say` gives `line <n>: <row>; declare rows are append-only: ...` |
| `CLUB_SHAPE_REMOVED` | a route of the lock is gone and is not in `club_application.retired`, even when its kind still routes elsewhere: `route removed: <from system> <from kind> -> <into system>; declare it retired or keep it`. It passes only once the route is listed in `retired` (then the lock is only stale) |
| `CLUB_SHAPE_RETIRED` | a retired route of the lock is no longer retired (the list is append-only) |
| `CLUB_SHAPE_STALE` | anything else differs, such as a new kind, catalog, system, route from a new kind, route into a new system, declared removal, a declare row appended after the last of its kind or an action retired in place: regenerate the lock |

CI also judges the lock at HEAD against the base's with the same code (`.github/ci/shape.sh`, `club_shape_diff`), so a
regenerated lock hides nothing; `docs/architecture.md` 6.4 has the steps and the label `oneway:ok`.
`club_shape_evlink_test` runs `evlink` forwards and back over every pair of its test applications and requires the judge to
pass exactly the pairs that deploy and roll back, less the shrinking and the forgotten retired routes `evlink` cannot see.
A changed entry layout is not in the lock; `tools/evlock.sh grows` catches it.

The checks run in that order, and the first finding is reported. `club_shape_say` turns it into one line, and
`the_lock_is_current` prints that line when it fails. `club_shape_rows_test` checks the row cases on a one-system
application and that the lock holds every row of `club_tables`.

A `backfill` line is new or gone only as `CLUB_SHAPE_STALE`; the reviewer of the lock diff judges it. The flag is for a
fact route only: an event that states what is now true of a key, into a target that folds it idempotently by key and
keeps the value with the newest origin `time_us` (the head's; imported records may carry 0, which is oldest, and a tie
goes to the later delivery). For Posting the source's number decides, no longer the newest time. Its history (every record of its kind from the first record of the file, the imported
range included) arrives once and after newer records (`lib/rt/evlink/README.md`, Route history). A request-like route (a call, an ask, a verdict,
anything a target acts on once) must never get the flag: no catalog marks a kind as a request yet, so nothing in the
build refuses it. The flagged routes: Venue's five into Trade that `supply.staff` folds (F525: `staff.shifts_row_set`,
`shifts_row_dropped`, `shifts_event_frozen`, `calendar.event_set`, `event_removed`), Venue's `calendar.event_series_set` and
`event_named` into Trade (F522), which `mix.scheme` folds by event, Money's `sales_receipt_set` into Trade (F520), which
`mix.sales` folds by receipt, and Venue's 13 fact routes into House (five people, seven calendar, one staff);
`club_routes_test` names them (`takes_history`).

**Taking a tool out, also by a revert.** Its two rows stay, with empty names: the tool in its subsystem's table and the action that
names it in Front's, each as `{.name = ""}` at its old place, with the counts unchanged. Empty both in the same change: an action whose
tool is gone, or a tool without an action, fails `declare_tables_check` with `DECLARE_E_UNRUN`. After a `git revert` put the two empty
rows back by hand, then regenerate the lock; it says `retired` for both. The tool may return later, at the next free index.

To regenerate, run `buck2 run //apps/club/app:club_shape_print -- "$PWD/apps/club/app/tests/shape"` and commit the
files with the change. A new system also needs its file in `shape_lock` (`BUCK`) and in `tests/club_shape_lock.c`. Lane A reviews a lock diff. A widened range shows in the catalog's own lock (`tools/evlock.sh
grows`), not here. The lock lives under `tests/` so that `tools/evlock.sh` treats it as a fixture and not as a catalog
lock.

## Systems (ruling AZ1)

| System | Index (`CLUB_*`) | Number | Subsystems |
|---|---|---|---|
| `venue` | `CLUB_VENUE` 0 | 1 | `calendar`, `people`, `reservations`, `staff`, `feedback` (`systems/venue/system`) |
| `money` | `CLUB_MONEY` 1 | 2 | `money`, `pos`, `bank`, `invoices`, `books` (`systems/money/system`, T650b) |
| `outside` | `CLUB_OUTSIDE` 2 | 3 | `icash`, `d1`, `viva`, `sync` (`systems/outside/system`, T676b) |
| `front` | `CLUB_FRONT` 3 | 4 | `mcp`, `notify` (`alerts`, `notify_ask`, `notify_view`), shared `front.people` |

The placeholders of phase 3 (`club_placeholders.c`, ruling BN1) are gone; each system stands at the number its declaration says.

## Routes (129)

The first 25 are phase 3's and T634c's, in their order; then the routes of Money's bench (`systems/money/system/tests/money_routes.c`)
that are not already present, then those of Outside's bench (`outside_routes.c`), in the order of those files, with the bench's system
numbers, which are the club's.

| From → into | Routes | Entries |
|---|---|---|
| Front → Venue | 5 | `call.request_1`, `endpoints.verdict`, `caller.ask`, `notify.opened`, `notify.rejected` |
| Front → Money | 4 | `call.request_2`, `endpoints.verdict`, `notify.opened`, `notify.rejected` |
| Front → Outside | 5 | `call.request_3`, `endpoints.verdict`, `notify.opened`, `notify.rejected`, `signin.fetch_status` |
| Venue → Front | 18 | `call.reply` and `declare.row` of five subsystems, `caller.known`, `gone`, `refused`, four people facts, `notify.raise` |
| Venue → Money | 14 | five calendar, four people and five staff facts |
| Venue → Outside | 13 | calendar and reservations facts |
| Money → Front | 11 | `call.reply` and `declare.row` of five subsystems, `notify.raise` |
| Money → Venue | 2 | `money.sales_night_figures`, `books.fiscal_device_set` |
| Money → Outside | 21 | pos, sales, card and wallet facts |
| Outside → Front | 4 | `call.reply`, `declare.row`, `signin.fetch_now` of `sync`, `notify.raise` |
| Outside → Venue | 13 | the calendar and reservations mirror inputs |
| Outside → Money | 19 | the pos, sales, card and wallet mirror inputs |

`call.request_4` is not routed: Front's `mcpserve` slot 3 is bound to it and `notify_ask` handles it inside Front.
`calendar.drop_event` and `calendar.drop_series` are in `outside_foreign` but nothing emits them, so they have no route (T676b).

`club_routes_test` pins every route in order (`the_routes_are_section_2_3s`), the counts per pair, that Front's slots 0 to 2 reach
systems 1 to 3, that Front's `signin.fetch` folds the routed `signin.fetch_now`, and the strict check's finding for the removal of
each route (`each_removed_route_gives_its_finding`): none for the eleven `declare.row` routes, `caller.ask` and
`signin.fetch_status` (strict wiring does not report a missing route into an owned kind whose emit has another subscriber, the gap
T605f found), `cross-system-without-link` or `event-without-subscriber` for every other.

## The plan

`evplan_need`: the kinds and the instances (`CLUB_PLAN_KINDS`, `CLUB_PLAN_INSTANCES`), both exact, for 226 routes, 113 bindings and
23 tool tables. The references are not typed: every route, handler and fold needs at least one, so `CLUB_PLAN_REFS` is room for more than
there are. `plan_has_references_left` prints how many are used and turns red when fewer than `CLUB_PLAN_REFS_LEAST_LEFT` are left, while
the club still starts. Then raise the room. The measured step bounds of the strict plan: Venue 2,402,768, Money 4,138,488, Outside 617,376, Front 2,113,920,
Trade 790,056, House 706,048, Posting 3,295,480, Inbox 2,521,720, each below its budget with a refusal and above half of it (Venue, Money, Front
and Posting 4,194,304, Outside 1,048,576, Trade 819,200, House 1,048,576 since F536; rulings AU2, AY1).

## The bindings and the template

`club_bindings` (60): Front's `http.send`, `http.send_blob`, `http.received`, `http.refused` and `rt.step_refused` to the socket,
its `io.blob_part` and `io.blob_close` with `io.blob_stored` to the blobs driver, `io.line` to the console, `outcall.request` with
`outcall.answered` to HTTPS; Outside's three `outcall.request` with their subsystem's `outcall.answered` to HTTPS; the twenty
`clock.tick` inputs (Front 1, Venue 5, Money 5, Outside 4, Trade 3, House 2) to the clock; the twenty `clock.wake` outlets of the same
subsystems to the clock (P751, wiring of P730); and each system's `rt.step_refused` to the clock (D5: a refusal with a cause ticks
that system's bindings at the next second; Front's also still goes to the socket). Venue's and Money's only outlets are their
wakes. House's `knowhow` sends `io.blob_part` and `io.blob_close` to the blob store with its own `io.blob_stored` as the reply
(F532, for the article texts of F533; `houses_blob_writes_are_bound_to_the_store`). `io.blob_stored` is an input of Front, of
Outside's three connectors and of House's `knowhow`; it is no binding's kind, only the reply of Front's and House's two blob
bindings. The clock ticks only the seconds modules ask for (P751; the dense clock was removed on 12-15).
`club_clock_bindings_test` checks
through `lib/drv/root/tests/clockbind.h` that every subsystem with a `clock.tick` input has its `clock.wake` outlet bound to the
clock and every ticking system sends its refusals there, and that leaving one out is found.

Inbox's `hooks.received` input is bound once to `ROOT_DRIVER_HOOKS` (`club_inbox_bindings.h`); it has no route, and it is
inert unless the daemon runs with `--hooks-port P` and an owner switches the hooks source on.

`club_host`: group 4,194,304 (the largest `step_bytes`), window 73,728, block 4,096, 64 steps a group (`CLUB_GROUP_STEPS` in
`club_group.h`, `DRVLOOP_RUN_STEPS`: a group may take one loop run's steps; the value is a tuning, no promise rests on it, P753).
Memory is the larger of the host's need (group, commit, the windows, the inboxes) and a replay's (ruling AW2), 8,904,784
bytes, the replay's; `the_template_memory_fits_a_replay`. Scratch is a union of the largest module scratches of Front,
`VENUE_SCRATCH_BYTES`, `MONEY_SCRATCH_BYTES` and `OUTSIDE_SCRATCH_BYTES`. `club_heads` keeps the catalog heads of
the process: two lengths for every scope of every system (`CLUB_HEAD_ROWS`, 160 rows);
`the_template_keeps_two_head_rows_for_every_catalog`.

## Marks (ruling AY1)

Computed from the declared `step_bytes`, block 4,096, slack 8,192, by 4.8's formulas, and pinned in `club_host_test` (run, not
derived by hand). 4.8's figures are predictions with Money at 8,388,608 and Outside at 2,097,152.

| Mark | Computed | 4.8 | Phase 3 (Venue and Front, wave5 at 9e2dcbbb) |
|---|---|---|---|
| `F` | 19,792,256 | 24,199,472 | 10,576,176 |
| `S` | 23,994,792 | 32,596,312 | 14,778,712 |
| `D` | 73,760,768 | 62,914,560 | 31,457,280 |
| `P` | 97,755,560 | 95,510,872 | 46,235,992 |

F512 added Trade (system 5, `step_bytes` 524,288, bound 263,032) and its envelope bind on Front, whose bound went to
2,114,392 and `step_bytes` to 4,194,304: `F` +2,629,672, `D` +11,010,048 (Front's five inputs at the larger step, Trade's
one), memory +73,728.

F513 added the route Outside → Trade for `mix.put_receipt_lines` and the `mix.sold` module: Trade's bound went to 267,240
(the `mix.night_sold` emission, at most 4,104 bytes, on its clock tick). The marks and memory did not move.

F514 added the `mix.views` module and four `sales` tools: a fresh start declares four more rows (90 syncs, 180 crash
points); the plan has 134 instances and 1,067 refs (after F513 and F531).

F532 added House (system 6, `step_bytes` 524,288, bound 263,032) and its envelope bind on Front (slot 5 to `call.request_6`),
whose bound went to 2,180,072 (one more bind of 65,552): `F` +532,520, `D` +524,288 (House's one input), memory +73,728. Its 19
routes: `call.request_6`, `endpoints.verdict`, `notify.opened` and `notify.rejected` from Front; `people.added`, `named`,
`email_set`, `removed`, `owners_seeded`, `calendar.event_set`, `event_named`, `event_slugged`, `event_removed`, `series_set`,
`event_series_set` and `series_removed`, and `staff.contracts_role_set` from Venue; `knowhow`'s `call.reply` and `declare.row` to
Front. Its bindings: the `knowhow` tick and wake and House's refusal to the clock, the two blob writes to the store. F532
regenerated the shape lock on purpose: it adds `system 6 house`, its catalogs `rt`, `house.knowhow` (17) and `house.foreign`
(17), and its 19 routes, and removes nothing. The judge found the old lock `CLUB_SHAPE_STALE`, never `UNSAFE` or `REMOVED`:
each route from a known kind goes into the new system, and each route from House's kinds starts from kinds an older build does
not know.
F521 added Trade's `recipes` subsystem (slot 2, its own declare and `call_5` instances, its clock tick as a second input).
Trade's bound went to 526,048 (a second declare instance's rows at start) and its `step_bytes` to 532,480 (130 blocks, the
bound with a refusal and some room): `F` +8,192, `D` +540,672 (the second input at the new step). 587 kinds, 1,134
references, 142 instances; a fresh start has 200 crash points and makes 100 syncs (382 with 8 steps a group).

F522 added `recipes.sold` (an instance, one reference for its bound slot; 822,416 bytes of state): 587 kinds, 1,135 references,
143 instances; a fresh start still has 200 crash points and makes 100 syncs (386 with 8 steps a group). The marks did not
move.

F523 added Money's invoice lines: three `invoices` kinds (`lines_set`, `submit_lines`, `answered_lines`), the `lines_book`
instance (221,200 bytes; references: its fold and `view_list`'s read) and two tools (59 Money tools), whose rows are
declared at start. Money's bound went to 4,071,864 (a call of `submit_invoice_lines`: 256 lines asked, eight `lines_set`
parts and their folds), still below its 4,194,304 budget. The marks did not move.

F524 added Trade's `supply` subsystem (slot 3, `supply.keep`, `supply.ask`, its own declare and `call_5` instances, its clock
tick as a third input) and the route Money → Trade for `invoices.lines_set`. Trade's bound went to 789,016 (a third declare
instance's rows at start) and its `step_bytes` to 819,200 (200 blocks, room for the mix kinds still to come): `F` +286,720,
`D` +1,392,640. With F523 (one PR): 599 kinds, 1,157 references, 148 instances, 19 clock bindings, 177 routes and 16
declare tables; a fresh start has 212 crash points and makes 106 syncs (412 with 8 steps a group).

F515 added the `mix.backfill` module, the `backfill_sales_lines` tool with Front's `backfill` action (appended last, 120,
after the supply rows), the kind `mix.backfill_wanted` and Outside's foreign entry 74, and the route Trade → Outside for it:
the plan has 601 kinds, 1,162 refs, 149 instances and 178 routes (after F524). Trade's bound stayed 789,016 (the
`mix.backfill` handler of `call.asked`, a request and a reply, is below the supply's start rows); a fresh start with 8 steps
a group makes 414 syncs (412 before). Crash points, the marks and memory did not move. Outside's half (the backfill in
`icash.sync`: its folds of `mix.backfill_wanted` and `icash.listed` and the wake-only handler of `mix.backfill_wanted`) is
counted in those refs; `icash.sync` grew to 21,360 bytes, then to 21,408 with the unanswered adds.

F525 added Trade's report instances (`recipes.drained`, `supply.staff`, `supply.nights`, `supply.report`), the kind
`recipes.night_drained`, three supply tools with Front's actions 121 to 123, and the `backfill` flag on Venue's five routes into
Trade that `supply.staff` folds: the plan has 602 kinds, 1,184 refs, 153 instances and 178 routes (after F515). Trade's bound
went to 789,072 (still below its 819,200). A fresh start has 220 crash points and makes 110 syncs (424 with 8 steps a group).
The marks and memory did not move.

F533 added House's `knowhow.ask`, `knowhow.keep` and the shared `house.roles` (three instances, twelve references) and seven
`knowhow` tools, whose House and Front rows (Front's actions 124 to 130) are declared at start. House's bound went to 513,760
(its `call.asked` may write an article, its blob part and close and a reply in one step), still below its 524,288 budget. No
kind, route, binding or table was added: 602 kinds, 1,196 references, 156 instances (after F525); a fresh start has 232 crash
points and makes 116 syncs (446 with 8 steps a group). The marks did not move.

F516 added the `mix.attend` module (its selector `mix.entries`, a read of `mix.book`), the tools `list_sales_attendance`,
`list_sales_nights` and `set_sales_entries` with Front's `attendance`, `nights` and `set_entries` actions (appended last,
131..133, after the knowhow rows) and the internal kind `mix.entries_set`: the plan has 603 kinds, 1,198 refs, 157
instances and 178 routes (no route: the kind stays in Trade), after F533. Trade's bound stayed 789,072. A fresh start with 8
steps a group makes 456 syncs (446 before); crash points (232), the marks and memory did not move.

F534 added five `knowhow` tools (link, check, archive, require, read) with Front's actions 134 to 138 (appended last, after
the attendance rows), the selector `knowhow.receipts` and the internal kind `knowhow.readers_set` (House's entry 17:
required reading of everyone or of named people, which needs no staff role): the plan has 604 kinds, 1,204 refs, 157
instances and 178 routes (no route: the kind stays in House), after F516. House's bound went to 514,208 (`require` may
write `required_set`, `readers_set` and a reply in one step), still below its 524,288. `house.roles` keeps the newest
head time per person and part, with tombstones (the fold contract of the backfill). A fresh start has 240 crash points and
makes 120 syncs (470 with 8 steps a group); the marks did not move.

F536 added House's `cases` subsystem (slot 2, catalog scope 2 with 17 kinds, four instances, its own declare table, tick and
wake) with six tools, Front's `cases` family (index 19) and actions 139 to 144, all appended last. The two new routes start
from kinds an older build does not know (`cases`' `call.reply` and `declare.row` to Front). The plan has 621 kinds, 1,226
refs, 161 instances, 180 routes, 60 bindings and 17 tables. Ruling (lead, 2026-12-15): House's `step_bytes` goes from
524,288 to 1,048,576, the same step as Outside's, because the measured bound went from 514,208 (98% of the old step) to
661,720 (63% of the new one) with the second declare instance's rows at start. `F` +524,288 and `S` +524,288 (the larger
step), `D` +1,572,864 (two tick inputs at the new step instead of one at the old), `P` +2,097,152: `P` is now 147,536 above
4.8's prediction. The cases state is 352,296 bytes. A fresh start has 252 crash points and makes 126 syncs (490 with 8 steps
a group), a restart after 120 people 24 (56).

F526 binds `supply.article_set` (now external) to two modules of Trade's `recipes`: `recipes.keep` folds it, `recipes.drained`
folds and handles it, so the plan has 1,229 refs. `recipes.book` grew to 109,352 bytes. No kind, route, instance, binding or table was
added; Trade's bound, the marks, the crash points and the syncs did not move.

F522 added the `mix.scheme` module (its selector `mix.schemes`; reads of it by `mix.scheme` and `mix.attend`), the tools
`set_sales_scheme` and `list_sales_schemes` with Front's `set_scheme` and `schemes` actions (appended last, 145 and 146), the
internal kind `mix.scheme_set`, and the `backfill` flag on Venue's `calendar.event_series_set` and `event_named` into Trade:
the plan has 622 kinds, 1,235 refs, 162 instances and 180 routes, after F526. Trade's bound went to 790,056 (a scheme's
rows; still below its 819,200). A fresh start makes 496 syncs with 8 steps a group (490 before); its crash points (252), its
126 syncs and the marks did not move.

F530 (part 2) added House's `knowhow.store` (one instance, last in `knowhow`), which writes the texts of unconfirmed article
versions again after a start, so the plan has 1,239 refs and 163 instances. No kind, route, binding or table was added;
House's bound, the marks, the crash points and the syncs did not move. Its state is 525,328 bytes.

F537 added `cases.file` and `cases.due` to House's `cases` subsystem, eleven `cases` tools with Front's actions 147 to 157
(appended last), and House's first notification: `notify.raise` from `house.foreign` 17 (a kind an older build does not
know) to Front, in the same change. The plan has 623 kinds, 1,251 refs, 165 instances and 181 routes. House's bound went to
701,208 (an `entry_added` of 32,056 bytes in the `call.request_6` cascade), 67% of its step; no budget and no mark moved. A
fresh start has 264 crash points and makes 132 syncs (528 with 8 steps a group).

F538 added `cases.audit` to House's `cases` subsystem and two `cases` tools with Front's next two actions (`audit`, `erase`).
The plan has 1,267 refs and 166 instances; kinds and routes are unchanged. House's bound went to 701,784, 67% of its step. A
fresh start still has 264 crash points and 132 syncs (534 with 8 steps a group, 528 before).

F540 added `cases.media` and `cases.gate` to House's `cases` subsystem, 4 kinds of its own and the `upload` library (7 kinds), and
binds them to the media handler with 8 rows (`ROOT_DRIVER_MEDIA`): the plan has 635 kinds, 1,284 refs, 168 instances and 68
bindings, the routes are unchanged. Without `--media-port` the handler does not listen and the rows do nothing. House's inbox went
from 2 inputs and 4,096 bytes to 4 and 8,192 (the two ticks and the two events the handler may have waiting), so `D` and
`P` went up by two House steps, 2,097,152. House's bound went to 706,048, 67% of its step.

`D` is `evhost_drain_bytes(&club_host)`: Front's `http.closed` may wait (P703, ruling BS2), so Front counts one input more than its 4.
`P` passes `hostsim`'s default data area (`HOSTSIM_DATA_BYTES`, 48 MiB), so every test here and in `apps/club/clubd` that starts
the club gives the simulator its own data area from the test kit `:disk` (`tests/club_disk.c`): `hostsim_push_mark` of the
configuration plus 16 MiB for the run (`club_disk_bytes`), in storage of at most 128 MiB; `club_disk_fault` and `club_disk_room`
put the simulator's disk faults on that area (`the_simulated_disk_is_the_push_mark_and_the_run`).

The unanswered adds of iCash added the kinds `pos.change_held` and `pos.category_held` with their two routes Outside → Money
(183 routes, last in the table), Outside's foreign entries 75 and 76, and `icash.sync`'s folds and emits of them: the plan has
639 kinds and 1,290 refs. `icash.sync` is 21,416 bytes and `outside.status` 192.

Issue 312 added event content, ticket and image entries and `calendar.content_answered` to `venue.calendar` (7 kinds, 32 total),
the shared selector `venue.calendar_content` (1 instance), and the read action `get_event_content` (Front action 160): the plan
has 646 kinds, 1,298 refs and 169 instances. Venue's bound went to 2,402,768 (still below its 4,194,304 budget). Front's declare
table went from 184 rows (23 batches of 8) to 185, so a fresh start has 272 crash points and makes 136 syncs (540 with 8 steps a
group). The marks, memory, routes, bindings and tables did not move.

Issue 313 adds `d1.image_base_set` to `outside.d1` (17 entries), appends `calendar.put_content`, `calendar.put_tickets` and
`calendar.put_images` to `outside.foreign` (80 entries), and adds their three Outside -> Venue routes (205 routes total): the plan
has 791 kinds, 1,713 refs and 205 instances. Outside's bound went to 816,576 (still below its 1,048,576 budget). The marks,
memory, bindings, tables, crash points and syncs did not move.

## Tests

`posting` (system 7, `CLUB_POSTING = 6`) appends `07-posting.lock`, 13 routes (`.backfill = false` on the 7 Venue calendar fact
routes), 12 bindings (`CHANNELS_ALERT` and `ASSIST_MANUAL_ALERTED` on `ROOT_DRIVER_DROP`, `CHANNELS_OUTCALL_REQUEST` on
`ROOT_DRIVER_HTTPS`, `EDITORIAL_IO_BLOB_PART`/`CLOSE` on `ROOT_DRIVER_BLOBS`), tools-only tables (`posting_editorial_tools_table`,
`posting_channels_tools_table`, `posting_assist_tools_table`), and Front's family `posting` (order 20, actions 161 to 172, bind 6 to `MCP_CALL_REQUEST_7`).
The marks moved to `F` 23,994,792, `S` 28,197,328, `D` 107,315,200, `P` 135,512,528; `club_host.memory.size` to 8,978,512;
`club_disk` storage to 256 MiB. Fresh start: 146 syncs (666 with 8 steps) and 292 crash points; restart 26 (30 with 8 steps)
and 52 crash points. `editorial.posting_editor_set` and `editorial.posting_approver_set` start empty (fail closed).

| Target | Checks |
|---|---|
| `club_wiring_test` | sizes, the six systems, strict and bench builds, the envelope route removed, the catalogs, every step bound below its budget with at least 1 % free (the exact bounds are pinned in `phase3_plan_test` only), the budgets, the systems whose tools Front serves (1 to 6: 1 to 5 since F512 added Trade, 6 since F532 added House; `mcpserve_served_systems` of the plan's mcpserve view; a PR that adds a system updates it) |
| `club_bounds_test` | the step bounds of the 939 kinds that send no declare row, as one sum: a change of `lib/rt` or of `declare.rows` that moves one of them shows; the bound of every `rt.started` below its budget; every declare table of the club fits one step (229,376 bytes; the largest takes 43,038) |
| `club_changed_rows_test` | a whole start with 0, 1, 8, 9, 17, 193 and all 246 action rows in other words, with 20 actions more at the end and with a retired one, and the way back from each: every row is accepted in the start, no time passes; one more test prints the instructions, groups and syncs of such a start (246 rows: complete after 4 syncs, as without changes) |
| `club_route_rows_test` | 32 of the 512 route rows stay free (`lib/rt/evlink` README, "Raising the route limit"); a failure says what to do |
| `club_routes_test` | every route in order, counts per pair, each removed route's finding, the serve slots, `signin.fetch_now` |
| `club_tables_test` | `every_tool_is_declared_once_and_run_by_one_action` (`declare_tables_check`, D44), the list against every `declare.rows` table in system order, a list without a Money or the sync table, the check's texts, the own system numbers; `only_front_declares_families_and_actions` (D19); `the_tool_list_keeps_room_for_the_next_tools` (at least 2,000 of 131,072 bytes free, said in words; the number stays when the limit of the program grows, so that going back to an older one loses no tool) and `no_schema_repeats_the_end_that_front_writes_for_the_family` |
| `club_host_test` | `every_outlet_has_a_binding`, each binding through the root's rules, `http.refused`, the blob notices, House's blob writes to the store, the HTTPS answers, the clock inputs, `every_system_inbox_holds_its_clock_ticks` (for the club and the served demo: each system's `inbox_inputs` at least its `ROOT_DRIVER_CLOCK` bindings, both read from the tables; Venue 5 of 5, Money 5 of 5 since ruling CI1, Outside 4 of 4, Front 4 of 1), the marks, the template's sizes, `the_template_memory_fits_a_replay` |
| `club_low_disk_test` | free space under the push mark while two outside calls wait: the held answer does not make the loop spin (60 turns a minute), its call is not sent again, and the club goes on within 2 seconds after space returned; a start with a full disk listens without waiting |
| `club_start_test` | the disk from the configuration, the template and bindings start under `hostsim`, stop, and the file replays the same |
| `club_venue_start_test` | the venue settings through a whole start under `hostsim` with synthetic keys (T679a): each configured setting posted once and folded, the log replays the same, the same file twice posts nothing, a changed value posts once, removed keys post the unconfigured value once, no keys post nothing, an invalid value exits 1 and leaves the log |
| `club_syncs_test` | only the clock slot ticks (20 bindings; the loop's tick part is gone, P724); the group size by value (64); syncs pinned by value under the asked clock: a fresh start 164 (1,132 with 8 steps a group; 218 and 1,190 before every declare row went in the step of `rt.started`; before that 136 and 540; 132 and 534 before issue 312; 528 before F538; 126 and 496 before F537; 490 with 8 steps before the price schemes; 120 and 470 before F536; 116 and 456 before F534; 110 and 424 before F533; 106 and 414 before F525; 412 before the backfill tool, F515; 100 and 386 before F523/F524; 100 and 382 before F522; 94 and 364 before F521; 90 and 302 before House, F532; 86 and 290 before the sales views, F514; 82 and 236 before Trade, F512), a restart 26 (28), a restart after 120 people 24 (56; 54 before F536) (dense on the CU3 loop: 40 (158), 30 (60), 24 (42); a fresh start now also declares every Front row and a restart re-sends the whole people directory before it is calm, see the P751 notes; 42 (168), 32 (68) and 22 (44) before CU3 of P751: the loop no longer sleeps with a tick queued, so a start is calm a second sooner and a tick is stepped in its own run, not in the next input's), with Money and Outside and Money's inbox of five inputs (P753 had 18, 14 and 10 for Venue and Front); that restart's groups reach 64 steps, none above, one closed short while a step fitted, because the look for the next routed record had used its allowance (`EVHOST_TURN_COST`) (`CLUB_SIM_ROOM` 1,864,248, the group less Venue's largest reservation), and with 8 steps they close short |
| `club_crash_start_test` | a crash at every file step of a fresh start and of a restart: the file left is a committed prefix of the clean run's records, every HTTPS exchange that left has its `outcall.request` in it, it reopens to the same states as a fold-only replay, byte for byte; 328 crash points in a fresh start (436 before every declare row went in the step of `rt.started`; 400 before the screens; 264 before issue 312; 252 before F537; 240 before F536; 232 before F534; 220 before F533; 212 before F525; 200 before F523/F524; 188 before F521; 180 before House, F532; 172 before the sales views, F514; 164 before Trade, F512) and 52 in a restart, pinned under the asked clock (80 and 60 dense on the CU3 loop, 84 and 64 before CU3 of P751), the sweeps cut in cases of at most 12 points (`a_crash_at_points_1_to_12_of_a_fresh_start_recovers_a_prefix` to `_265_to_276_`, and `_1_to_12_` to `_49_to_60_` of a restart; 24 points a case before) to stay well within the 10 s a test may take; `the_split_sweeps_cover_every_crash_point_once` checks that the cases cover each crash point exactly once (`club_sim_ranges_cover`) |
| `club_crash_replay_test` | (cut from `club_crash_start_test` with F534) one file recovered from a crashed start replays `SAME`; `one_changed_byte_anywhere_in_the_recovered_states_is_caught` (the first, middle and last byte of the kept states) |
| `club_crash_call_test` | `a_reply_never_leaves_before_its_commit`: a crash at every file step of a `people` call; whenever the client got an answer, the file left holds Front's `http.send`; 24 crash points in cases `_at_points_1_to_10` (not every crash is answered), `_11_to_22` and `_23_to_34` (some are), and `the_split_sweeps_cover_every_crash_point_of_a_call_once` |
| `club_reads_test` | an invented log with two cases, three profiles (one erased) and three articles, and every read of `cases` and `knowhow` asked by an owner, a person with access to one case, one without, a first sign-in, the reader connection and a removed person: the answers are the files in `tests/reads` (`apps/club/reads` README; CI compares those with the base's), and no read-only action of the two families is left out |
| `club_newer_test` | one file under this version, under one with two more tools and back again: the list is the same bytes as before and the newer tools are refused by name; forward again they are there at once; a version that has a live tool at a lower index answers `/mcp` with 503 until the older one runs again |
| `club_media_test` | the whole club with an owner, a person and a case, and the handler's events pushed into House: a file from the upload to a view, a grant taken away in the middle, the erase and the sweep, each record written once and the log replays the same; both of the handler's places full for 8 rounds of half a day, while every tick and every `cases` call goes on and no step is refused |
| `club_viva_echo_test` | the real Viva templates (`viva_request` bench) through the real HTTPS driver (CW5): a transaction list carrying the merchant id, also upper case, is stored for sales, wallets and bank accounts; an answer echoing the API key or a piece of the Basic form is refused and logs no value |
| `club_posting_order_test` | wrong order: calendar facts of the old history arriving after newer ones, and a restart after 1, half and all but one history record; posting holds Venue's dates and status, one request leaves, for the untouched event; states equal live, after a restart and in a replay by folds |
| `club_posting_order_send_test` | wrong clocks: a first fact 50 years or 300 days ahead, a clock a year back at a move and a cancellation, and a move, cancellation, hiding or removal before or after the due time; one request leaves, for the untouched event |
| `club_posting_test` | silent default day with D1 sync (no draft, no posting call, empty lists refuse owner), Venue event bytes match 6-system club, switch off waits with 0 calls, switch on sends 1 request with approved text, endpoint owner vs unauthorized |
| `club_copies_test` | five recorded files folded by the whole club, and every state that copies another system's facts compared row by row with the owner's state, with the number of equal rows pinned per file: `front.people` with `venue.people`; `money.venue` (persons, events) with `venue.people` and `venue.calendar`; `outside.venue` (events, series, reservations, changes, their texts, counts) with `venue.calendar` and `reservations.book`; `venue.money` (hours, source, final, devices) with `money.sales_shared` and `books.fiscal`; `outside.money` (menu, categories, changes, receipts, nights, wallets, counts) with `pos.menu`, `money.sales_shared`, `money.bank` and `bank.wallet`. Of the sales nights the copy holds a part, so only its own rows are looked up. `money.venue`'s roster is not compared |
| `club_raised_test` | the same files: what each of the six watchers (`labourwatch`, `payreq`, `watch`, `monthcheck`, `monthchange`, `viva_sync`) holds as raised is exactly what `notify.list` holds of its kinds. The files hold only the answers (`notify.opened`), never an open raise, so the release of a raise is not checked here but in the tests of each module |
| `club_group_fuzz` | `group_fuzz_one` (`lib/rt/evhost`) with `CLUB_GROUP_STEPS` and a literal bound of 64 |

`tests/club_sim.c` builds the root configuration (optionally with another group size), posts tools, adds people, and
sweeps crash points (`club_sim_until`, `club_sim_clean_points`, `club_sim_crash_left`, which names the first check that
fails, and `club_sim_ranges_cover`, which checks that the sweep cases' ranges of at most 12 points cover each point once); `tests/club_sim_run.c` starts, stops, walks the committed records with `lib/rt/rawfile`'s `walk_kit`, copies
every state live (91 states, about 16 MB, into a 32 MB static snapshot) and compares each state after a fold-only replay
with `memcmp`, size and bytes; a byte compare is exact and costs less than the two CRC-32C digests it replaced. Both
are compiled into each test, and `sim_kit` only exports `tests/club_sim.h`, so no library of this package includes
`hostsim.h`.

`tests/worlds/` holds the recorded files of `club_copies_test` and `club_raised_test`, with invented contents, as `tools/dump/new/tests/data` has
them (`world_money`, `world_notify`, `world_rich`, `world_venue`, `world_viva_3`); `tests/club_worlds.c` folds one of them. They were
written by the converter that is gone, so they are kept and not made again.
