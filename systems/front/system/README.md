# front.system: Front's declare table and system declaration

The family, action, server and endpoint rows that Front, system 4 of the club application, declares
(`plan/wave5/port.md` D45, T605d, T650d, T676d; `plan/wave5/host.md` 4.7 and 5.5), and Front's system declaration (T605e). The table is
not a module (ruling AI3): no handlers, no folds, no glue. `front_table.h` declares `front_table` and, by ruling AT1,
exports its row arrays (`front_server`, `front_families`, `front_actions`, `front_endpoints`) with the enum `FRONT_FAMILIES`,
`FRONT_ACTIONS`, `FRONT_ENDPOINTS`, `FRONT_TOOLS` and the tool rows `front_tools`. `front_system.h` declares `extern const ev_system front_system;` and the enum
`FRONT_SYSTEM_NUMBER` 4, `FRONT_SUBSYSTEM_SLOT` 1, `FRONT_INSTANCES` 9, `FRONT_NOTIFY_INSTANCES` 4, `FRONT_SHARED_INSTANCES` 1. The BUCK targets are `table` and `system`.

## What it holds

| Rows | Content |
|---|---|
| server (row 0) | the old server's `name`, `version` and `instructions` as in `tools/e2e/golden/rows/server.txt`; `has_directory` 1; `service_email` `invoice-reader@service.invalid` (ruling AS1); `service_tools` `submit_invoice_file`, `list_invoice_files_to_read` and `submit_invoice_reading` (reader, 2); `desk_tools` `posting_desk_claim`, `posting_desk_report`, `posting_desk_renew` and `posting_desk_blob` (desk worker, 4); `inbox_tools` `inbox_submit` and `inbox_known` (inbox worker, 5); none of these lists are on the wire; no service name |
| families | all 15, in registry order, the order field being the golden registry index: `calendar` (0), `people` (1), `sync` (2), `feedback` (3), `money` (4), `pos` (5), `reservations` (6), `shifts` (7), `cash` (8), `notifications` (9), `bank` (10), `invoices` (11), `books` (12), `monthend` (13), `labour` (14): Venue's (D45, T619a), Front's own `notifications` (T634b), Money's seven (T650d) and Outside's `sync` (T676d) |
| actions | 99, in the order of the golden files: 3 `calendar`, 4 `people`, 2 `sync`, 8 `feedback`, 3 `money`, 10 `pos`, 6 `reservations`, 10 `shifts`, 8 `cash`, 2 `notifications`, 6 `bank`, 9 `invoices`, 10 `books`, 11 `monthend`, 7 `labour` |
| endpoints | row 0: `/mcp`, `POST`, MCP, order 0 (host 5.5) |
| tools | the two rows of the `notifications` toolset (`list_notifications`, `mark_notification_done`), equal to `tools/e2e/golden/rows/notifications.txt`; the other tool rows belong to the Venue subsystems that answer them (D36) |

The tool rows of Money's and Outside's subsystems belong to those subsystems (D36); the table holds only the two `notifications` rows.

## What a task that adds or changes a tool edits

- An action's text (`summary`): its one row in `front_table.c` or a fragment, and its pin in `tests/`.
- A tool's arguments: its one row in the subsystem that answers it (posting: `posting_system_tables.c` in
  `systems/posting/system/src`, `chan_setup_table.c`). No system but Front declares families or actions.
- A new tool: a tool row at the end of that table, an action row at the end of the last fragment, their counts and pins.
- Then `tools/e2e/rerecord.sh listed`, and the recording of `tools/bench/phase3` (its README).
- Changed texts of two tools merge everywhere but in that recording, which the later task writes again. New rows have
  stored indexes, so tasks that add them go one after the other.

## Where new families go (F502)

The existing families and actions in `front_table.c` stay byte-identical and in order. New rows go only in the
fragments included at the end of each array, in this fixed order:
- `front_families`: `front_families_trade.h`, then `front_families_house.h`, then `front_families_stock.h`, then
  `front_families_supply.h`, then `front_families_f536.h` (`cases`, index 19, F536);
- `front_actions`: `front_actions_trade.h`, then `front_actions_house.h`, then `front_actions_stock.h`, then `front_actions_supply.h`, then
  `front_actions_backfill.h` (the sales backfill, F515), then `front_actions_restock.h` (supply's restock, contribution and
  order, F525), then `front_actions_f533.h` (the seven `knowhow` article actions, 124 to 130,
  F533), then `front_actions_attend.h` (the three `sales` attendance actions, 131 to 133, F516), then
  `front_actions_f534.h` (the five `knowhow` mark actions `link`, `check`, `archive`, `require`, `read`, 134 to 138,
  F534), then `front_actions_f536.h` (the six `cases` actions, 139 to 144, F536), then
  `front_actions_scheme.h` (the two `sales` scheme actions `set_scheme` and `schemes`, 145 and 146, F522), then
  `front_actions_f537.h` (eleven more `cases` actions, 147 to 157, F537), then
  `front_actions_f538.h` (`audit` and `erase` of `cases`, 158 and 159, F538).

A row's index is stored (`declare.row`, the shape lock), so a fragment never grows once a later one has rows: Trade's
`recipes` rows came after House's, so they are in `front_*_stock.h`, not in `front_*_trade.h`. Likewise each
later task adds its own fragments (`front_actions_f533.h`, `front_actions_f534.h`), so a family's later actions follow the rows appended before
them (`knowhow`'s article actions come after `supply`'s restock actions).
- `front_serve_binds` in `front_rows.h` (F502c): `front_binds_trade.h`, then `front_binds_house.h`. A system numbered
  N serves its tools through envelope slot `MCPSERVE_ENVELOPE_SLOT_FIRST + N - 1`, so its fragment row binds that slot
  to its `call.request_N` kind. The lane bumps `FRONT_SERVE_BINDS` in `front_system.h` in the same PR; the first
  `FRONT_LEGACY_SERVE_BINDS` (4) rows stay pinned by value, and later rows must follow in rising slot order.
  The standalone test rig (`tests/front_rig.c`, F502d) has no system past 4, so it runs a copy of Front whose serve
  instance is cut to the legacy binds and whose declared table is cut to the legacy families and actions (F502e), so
  a fragment action's tool, declared by a system the rig lacks, does not hold the rig's declaring open
  (`rig_front()`, `rig_app()`); fragment rows are covered by the club tests.

The fragments `_screens` hold family 22 (`screens`), its actions 238 to 245 and the bind of system 9; all of it is for owners only.

A fragment holds only initializer rows (each ending in a comma) inside its include guard. Within a fragment a family's
actions stay together and in the family's order. The lane that adds rows bumps `FRONT_FAMILIES` and `FRONT_ACTIONS`
and the pinned tests in the same PR. Owners: the `_trade` fragments lanes B and C, the `_house` fragments lane D.

How the tests treat fragment rows (F502b):
- The golden checks cover only the legacy rows: the first `FRONT_LEGACY_FAMILIES` (15) families and
  `FRONT_LEGACY_ACTIONS` (99) actions, the rows that existed before F502. Both are named once, in `tests/golden_rows.h`.
  A family after them must not be golden, and every family's `order` is its index.
- The total counts are not pinned as literals. The tests compare `family_count` and `action_count` with
  `FRONT_FAMILIES` and `FRONT_ACTIONS`, which the table itself declares.
- Every fragment carries its own by-value pin test, added by the lane that fills it in the same PR: each row's name,
  title or summary, order, family and tool. Nothing under `tools/e2e/golden` changes for a fragment row.
- One test pins the totals: `FRONT_FAMILIES` is the last family's index + 1 and `FRONT_ACTIONS` the last fragment's first
  action + its count. It lives in the pin test of the last fragment (`front_f538_rows_test` since F538), and the task
  that appends moves it there. Summaries are presentation: F534 rewrote the `list` action's summary in place in
  `front_actions_f533.h` (its index and name stay).

## What each action needs (`front_needs.h`, target `needs`)

`front_needs` has one row for each declared action: which right it needs (`lib/view/may`, areas of `systems/venue/people/catalog`),
whether all of its terms or one of them is enough, and whether it only looks or changes something. `front_need_whys` has the reason
for each row, one short sentence. Both lie in one file a family, `front_needs_<family>.h`, a need and its reason in the same order.

- The tables are data; they hold no code and decide nothing by themselves.
- Whoever declares an action adds its need and its reason in the same change, the row pinned in `tests/needs_pinned.h` too. Without them
  `front_needs_test` is red and the build stops.
- `front_needs.arguments` holds the arguments that need more than their action, and those a page may give. One of these with an empty term needs no more
  than its action. An argument without a row is refused.
- `front_page_reads` and `front_page_arguments` name what only a page asks: a read that is no action, and arguments no action takes. Once a tool has
  one of them, a test is red until its entry is taken out here.
- `front_needs.viewer` names what the login that only looks (`MAY_CALLER_VIEWER`) may read. It is closed for every action that is not in it, a new one too, and a changing
  action stays closed also when it is named. A longer list is a decision of the owners. Today it holds what the pages of the club show; guests, cases,
  messages, reservations, people, money and feedback are not in it (`guests_cases_and_the_inbox_stay_closed_for_the_viewer`).
- A changed need is a decision of the owners: the pinned row changes in the same change, so that it is seen.

| Test | What |
|---|---|
| `front_needs_test` | one need and one reason for each action, none twice, none for an unknown action, the pinned rows, the arguments, the looks of the viewer by name and all changing actions closed to it |
| `club_needs_test` in `apps/club/app` | `writes` is the opposite of the tool's own read-only mark, and the arguments exist in the schema |

## Tests of the table

`front_table_golden_test` compares each of the 15 families, its actions and the server row with `tools/e2e/golden/rows/` (`<family>_rows_equal_golden`) and the two tool rows with the notifications toolset (`the_notification_tool_rows_equal_golden`).
`front_table_shape_test` checks that only the present families are declared (`all_fifteen_families_are_declared`; `only_families_of_present_subsystems_are_declared`: every declared family is one of the 15 golden families, its order field its index; the count 15 and 99 actions are pinned here and in `every_declared_row_is_in_the_golden_files`), the `/mcp` endpoint row and its wire bytes,
`declare_table_check`, and `declare_tables_check` against Front's own table (two tools) and fourteen tool tables named by the golden toolsets of the other fourteen families (97 tools).

## The system declaration

The form of `systems/demo_front/system` (T562b, with T560c's change): subsystem `mcp`, catalog `mcp_catalog`
(`systems/front/mcp/catalog`), ten instances in the order of D9: `http.route`, `mcpserve.serve`, `mcpserve.reply`,
`caller.directory`, `endpoints.table`, `declare.rows`, `signin.check`, `signin.fetch`, `outcall.queue`, `press.book`.

| Part | Content |
|---|---|
| `mcpserve.serve` | slot 0 (`MCPSERVE_ENVELOPE_SLOT_FIRST`) is bound to `MCP_CALL_REQUEST_1` (Venue, system 1), slot 1 to `MCP_CALL_REQUEST_2` (Money, system 2, T650d), slot 2 to `MCP_CALL_REQUEST_3` (Outside, system 3, T676d) and slot 3 to `MCP_CALL_REQUEST_4` (Front's own `notify`, handled by `notify_ask`, no route); an application that binds them must route `call.request_2` and `call.request_3` to systems 2 and 3 (an emitted kind with no route is `event-without-subscriber`, finding 22) |
| `endpoints.table` | `initial.own` {4, 1} |
| `declare.rows` | `initial.table` built from the exported arrays of `front_table`, `progress.own` {4, 1} |
| `outcall.queue` | `initial.blobs.system` 4 (ruling AV1) |
| `press.book` | `initial` is `front_press_initial` (`front_press.c`): the closed list of the actions with a button, a book of 256 presses, at most 64 of them open. Bound to `MCP_CALL_REQUEST_2`, `_4`, `_6`, `_7` and `_9`: Money, Front's own `notify`, House, Posting and Screens |
| subsystem `notify` | catalog `notify_catalog`; three instances: `notify.alerts` (state `alerts_state`), `notify.ask` and `notify.view` (no state); no generic instance, no tick, no `declare.rows`, no `call.unwrap` (D36, D7) |
| shared | `front.people` (state `front_people_state`), which `notify_view` reads for names; `.foreign` is `front_foreign` (Venue's four people facts) |
| inputs | `http.received`, `http.refused`, `http.closed`, `clock.tick`, `outcall.answered`, `signin.issuer`, `io.blob_stored`, `signin.hold`, `press.asked` |
| outlets | `http.send`, `http.received`, `io.line`, `outcall.request`, `http.refused`, `clock.wake` (P751, bound to the clock driver) |
| budgets | `inbox_inputs` 4, `inbox_bytes` 131,072, `step_bytes` 2,097,152 |

`step_bytes` follows ruling AU2: the wiring check measures Front's largest step at 1,900,168 bytes (1,857,160 before the rows of `declare.rows` went in one step, 1,851,712 before `press.book`, 2,048,968 before `outcall.queue` sent at most 5 calls in a tick, 2,048,840 before `mcpserve.answer_mended`, 2,048,784 before the mcpserve wakes, 2,047,328 before the fetch wakes, 2,047,272 before the declare wakes, 2,047,216 before the signin wakes, 2,047,104 before the outcall wakes, 1,915,992 before the two binds, 1,185,992 before `notify`), the
next power of two above it plus the 80 bytes of a refusal is 2,097,152 (239,912 bytes of room), and `front_plan_test` pins the figure.

## Actions with a button (`front_press.h`)

| Name | Family, action | Tool | Kind |
|---|---|---|---|
| `knowhow.read` | 1, 1 | `mark_knowhow_read` of House | at once: the press carries the version that was shown |
| `posting.approve` | 2, 1 | `posting_approve` | after a question |
| `posting.schedule` | 2, 2 | `posting_schedule` | closed for pages |
| `notifications.mark_done` | 3, 1 | `mark_notification_done` | closed for pages |
| `money.set_income` | 4, 1 | `set_night_income` of Money | a form, after a question |
| `money.set_cost` | 4, 2 | `set_cost` of Money | a form, after a question |
| `screens.keep` | 5, 1 | `keep_screen` of Screens | after a question; only the server draws the button |
| `screens.drop` | 5, 2 | `drop_screen_try` of Screens | after a question; only a try that waits; only the server draws the button |

`opened` and `why` of a row say whether a page may use the action and why. `hints` say what the schema of the tool cannot.

The list is closed: numbers, versions, hashes and times only, no words, names or numbers of people. The numbers are never used again and never moved.
A new row needs a test in `apps/club/app/tests/club_press_table_test.c`, which holds the list and looks each tool up in the table of its system.

## Tests of the system

`tests/front_rig.c` and `tests/front_standin.c` build a fixture application on `evhost` over `simfs`: a stand-in for Venue
as system 1 (`call.unwrap_1`, a `declare.rows` with a tool row for every tool Front's actions name but Front does not own, 97 rows, and its own
`clock.tick` input, and a module that answers every
`call.asked`; an argument holding `refuse` makes it emit two replies, which the host refuses), a filler as system 2 that also stands for a Venue `people` subsystem and a raiser of `notify.raise` (routes for the four people facts and the raise into Front, the opened and rejected answers back) and that takes `call.request_2` in a sink handler, a filler as system 3 that takes `call.request_3` the same way, and Front as system 4. After its start the rig rests tick by tick (a tick to Front and one to the
stand-in, then to rest) until Front's declarations are complete (`endpoints_complete` over Front's `endpoints.table` and
`declare.table`, ruling BN2), at most 30 ticks; today that is none, since the step of `rt.started` sends and accepts every row. The simulated data area is 32 MiB (the push mark of a plan with two more 512 KiB steps no longer fits 16 MiB).

| Test file | Proves |
|---|---|
| `front_instances_test` | name, order of instances, state sizes, the four binds (`the_serve_slots_of_systems_1_to_4_are_bound`), the notify instances and the shared one, the nine inputs, `front_declares_io_blob_stored`, outlets, budgets |
| `front_initial_test` | `the_initial_table_equals_front_table`, the arrays are the ones exported, `the_server_row_reserves_the_reader_email` |
| `front_own_test` | `endpoints_own_address_matches_the_plan`, `declare_rows_own_address_matches_the_plan` (system 4, slot 1) |
| `front_plan_test` | the strict plan builds, the measured bound 1,900,168 is pinned, `mcpserve_slots_bind_the_present_systems` (four binds; the plan builds with routes to systems 2 and 3) and `a_bound_slot_without_its_system_does_not_plan` (without the route for `call.request_2`, `call.request_3` or both, or `call.request_1`, the strict plan is refused), `step_bytes` is the power of two above it |
| `front_declaring_test` | ruling BN2 end to end: a new log is complete after its start, without a tick, and a call is served; a restart on a full log is complete with no tick (`a_restart_on_a_full_log_is_complete_when_the_rows_are_back`); an upgrade whose 99 action rows changed is complete after its start too; the same upgrade stopped after any number of groups goes on where it stood and sends no accepted row again; a program that sends 8 rows a step, as before, goes on from a log of this one and this one from a log of that; a refused row (an endpoint with `serve` 2, `MALFORMED`) keeps 503 past 30 ticks (no operator line: see `lib/mod/endpoints/catalog/README.md`) |
| `front_line_test` | a full `outcall.queue` of 16 waiting calls goes in order, one at a time, over a restart; none is lost or sent twice |
| `front_serve_test` | a `tools/call` is answered with the stand-in's text and the call table is empty; a refusal routed back is answered once; a `notifications` list and a mark-done go through `mcpserve` to `notify_ask` and `alerts` and are answered |

## Two forms: states apart from code and tables

The pattern is `systems/demo_tally/system/README.md`. `front_rows.h` holds the tables, `front_states.h` and `front_states.c` the states: one struct,
`front_memory`, the only writable data of the package. `front_system.c` is the form that is linked into a program; `front_file.c` has the same
rows with every `state` empty, for a host that gives the memory (`lib/rt/evgraft`). A new instance is a row in `front_rows.h` and a member
in `front_states.h`. There is no `simple_system` here: the file that a program opens is made by the application.

`tests/front_file_test.c`: both forms have the same rows but for the states, and `evgraft_graft` takes the file form and starts each state as told.
