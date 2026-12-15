# house.system

The system declaration of `house`, system 6 of the club application (feature plan R-9 and R-10, F532). It is not a module.

| Part | Content |
|---|---|
| shared | `house.roles` (the people book every subsystem reads, F533) |
| subsystems | `knowhow` (slot 1, `house.knowhow`): `knowhow.tally`, `knowhow.keep`, `knowhow.status`, `knowhow.ask` (F533), `declare.rows` (initial table `knowhow_rows`, own address 6/1), `call.unwrap_6`, `knowhow.store` (F530 part 2: writes the texts of unconfirmed versions again after a start) |
| | `cases` (slot 2, `house.cases`, F536): `cases.keep`, `cases.ask`, `declare.rows` (initial table `cases_rows`, own address 6/2), `call.unwrap_6` |
| foreign catalog | `house.foreign` (scope 15): the 17 kinds routed in |
| inputs | `knowhow`'s `clock.tick` and `io.blob_stored`, `cases`' `clock.tick` |
| outlets | `knowhow`'s `clock.wake`, `io.blob_part`, `io.blob_close`, `cases`' `clock.wake` |
| budgets | `step_bytes` 1,048,576 (measured bound 661,720 in the club since F536; 524,288 and 514,208 before), `inbox_bytes` 4,096, `inbox_inputs` 2 (two ticks) |

House is appended after Trade, so an older build (from F500, forward reading) opens a file this build wrote and carries the
system forward as a future system. Its later subsystems (`cases` since F536, `media`) are new scopes of a known system and their routes
start from kinds an older build does not know, so they can come with their features without a one-way step. The routes from
kinds that already exist into House cannot: they are all here.

## Routes (21)

| From | Kind | Into House |
|---|---|---|
| Front | `mcp.call_request_6`, `mcp.endpoints_verdict`, `notify.opened`, `notify.rejected` | `house.foreign` 0 to 3 |
| Venue | `people.added`, `people.named`, `people.email_set`, `people.removed`, `people.owners_seeded` | 4 to 8 |
| Venue | `calendar.event_set`, `calendar.event_named`, `calendar.event_slugged`, `calendar.event_removed`, `calendar.series_set`, `calendar.event_series_set`, `calendar.series_removed` | 9 to 15 |
| Venue | `staff.contracts_role_set` | 16 |
| House | `knowhow`'s and `cases`' `call.reply`, `declare.row` | Front `mcp` |

`notify.raise` out of House is not routed: no House module raises a notification yet, and the strict plan refuses a route
that nothing feeds (`EVPLAN_ROUTE_UNFED`). The task that first raises one appends `notify.raise` to `house.foreign` (a kind an
older build does not know, so its route is safe then).

Bindings (club): the two ticks, the two wakes and House's `rt.step_refused` to the clock; `io.blob_part` and `io.blob_close` with the
reply `io.blob_stored` to the blob store.

`tests/house_system_test.c`: the declaration and budgets by value; with stand-ins for Front (`mcp`, `notify`) and Venue
(`calendar`, `people`, `staff`) and the 21 routes (`tests/house_routes.c`), the wiring check and the plan in bench and
strict mode, and each route but `declare.row` refused by the strict plan when removed.
