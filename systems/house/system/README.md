# house.system

The system declaration of `house`, system 6 of the club application (feature plan R-9 and R-10, F532). It is not a module.

| Part | Content |
|---|---|
| shared | `house.roles` (the people book every subsystem reads, F533) |
| subsystems | `knowhow` (slot 1, `house.knowhow`): `knowhow.tally`, `knowhow.keep`, `knowhow.status`, `knowhow.ask` (F533), `declare.rows` (initial table `knowhow_rows`, own address 6/1), `call.unwrap_6`, `knowhow.store` (F530 part 2: writes the texts of unconfirmed versions again after a start) |
| | `cases` (slot 2, `house.cases`, F536): `cases.keep`, `cases.file` (F537), `cases.media` (F540), `cases.audit` (F538), `cases.ask`, `cases.gate` (F540), `cases.due` (F537), `declare.rows` (initial table `cases_rows`, own address 6/2), `call.unwrap_6` |
| foreign catalog | `house.foreign` (scope 15): the 17 kinds routed in and, from F537, `notify.raise` (index 17) routed out |
| inputs | `knowhow`'s `clock.tick` and `io.blob_stored`, `cases`' `clock.tick`, `upload.asked`, `upload.finished`, `upload.sent` |
| outlets | `knowhow`'s `clock.wake`, `io.blob_part`, `io.blob_close`, `cases`' `clock.wake`, `upload.answer`, `upload.serve`, `upload.revoked`, `upload.sweep`; also its three `upload` inputs, because a driver sees only outlets and the media handler counts its waiting events by seeing them come back |
| budgets | `step_bytes` 1,048,576 (measured bound 706,048 in the club since F540; 701,784 with F538; 701,208 with F537; 661,720 with F536), `inbox_bytes` 8,192, `inbox_inputs` 4 (two ticks and the two events the media handler may have waiting) |

House is appended after Trade, so an older build (from F500, forward reading) opens a file this build wrote and carries the
system forward as a future system. Its later subsystems (`cases` since F536, `media`) are new scopes of a known system and their routes
start from kinds an older build does not know, so they can come with their features without a one-way step. The routes from
kinds that already exist into House cannot: they are all here.

## Routes (22)

| From | Kind | Into House |
|---|---|---|
| Front | `mcp.call_request_6`, `mcp.endpoints_verdict`, `notify.opened`, `notify.rejected` | `house.foreign` 0 to 3 |
| Venue | `people.added`, `people.named`, `people.email_set`, `people.removed`, `people.owners_seeded` | 4 to 8 |
| Venue | `calendar.event_set`, `calendar.event_named`, `calendar.event_slugged`, `calendar.event_removed`, `calendar.series_set`, `calendar.event_series_set`, `calendar.series_removed` | 9 to 15 |
| Venue | `staff.contracts_role_set` | 16 |
| House | `knowhow`'s and `cases`' `call.reply`, `declare.row` | Front `mcp` |
| House | `house.foreign` 17 `notify.raise` (F537, from `cases.due`) | Front `notify` |

F537 appended `notify.raise` at the end of `house.foreign` (index 17) with its route to Front in the same change:
`cases.due` raises it when a case action falls due or a door ban starts or ends. It is a kind an older build does not know,
so the route needs no one-way step; the raise carries no case content.

Bindings (club): the two ticks, the two wakes and House's `rt.step_refused` to the clock; `io.blob_part` and `io.blob_close` with the
reply `io.blob_stored` to the blob store.

`house_media_fate(system, hash)` reads the states of the system that it is given (`&house_system`, or the one that runs in its place) and answers for the media store's sweep whether a stored part is unknown (0), used (1) or held only by
erased files (2), from `cases.media`. The store removes a part only for 2; `club_media_test` checks the three answers.

`tests/house_inbox_test.c`: with the media handler's two places taken by its largest events both ticks still fit, a third media
event is refused, and a waiting call from another system goes every second step. A refused tick would stop the application.

`tests/house_system_test.c`: the declaration and budgets by value; with stand-ins for Front (`mcp`, `notify`) and Venue
(`calendar`, `people`, `staff`) and the 22 routes (`tests/house_routes.c`), the wiring check and the plan in bench and
strict mode, and each route but `declare.row` refused by the strict plan when removed.

## Two forms: states apart from code and tables

The pattern is `systems/demo_tally/system/README.md`. `house_rows.h` holds the tables, `house_states.h` and `house_states.c` the states: one struct,
`house_memory`, the only writable data of the package. `house_system.c` is the form that is linked into a program; `house_file.c` has the same
rows with every `state` empty, for a host that gives the memory (`lib/rt/evgraft`). A new instance is a row in `house_rows.h` and a member
in `house_states.h`. There is no `simple_system` here: the file that a program opens is made by the application.

`tests/house_file_test.c`: both forms have the same rows but for the states, and `evgraft_graft` takes the file form and starts each state as told.
In both forms the module at `HOUSE_CASES_MEDIA_AT` is `cases_media`, whose state `house_media.c` reads.
