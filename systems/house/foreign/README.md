# house.foreign

House's foreign catalog (scope 15, F532, 18 entries since F537): the entries other systems own that House receives or sends. Each kind is
`HOUSE_FOREIGN_SCOPE * EV_SCOPE_KINDS + index`.

| Index | Entry | Owner |
|---|---|---|
| 0 | `call.request_6` | Front `mcp` (serve slot 5) |
| 1 | `endpoints.verdict` | Front `mcp` |
| 2, 3 | `notify.opened`, `notify.rejected` | Front `notify` |
| 4 to 8 | `people.added`, `people.named`, `people.email_set`, `people.removed`, `people.owners_seeded` | Venue `people` |
| 9 to 15 | `calendar.event_set`, `calendar.event_named`, `calendar.event_slugged`, `calendar.event_removed`, `calendar.series_set`, `calendar.event_series_set`, `calendar.series_removed` | Venue `calendar` |
| 16 | `staff.contracts_role_set` | Venue `staff` |
| 17 | `notify.raise` | Front `notify` (F537: House raises it, routed House to Front; appended at the end, so no kind moved) |

Every entry is external. `people.owners_seeded` and `staff.contracts_role_set` were internal until F532 made them external
to route them here (a border is not part of an entry's hash, so their locks did not change).

The lock is produced by `python3 -I -B tools/evlock.py write systems/house/foreign`; `tests/house_foreign_lock_test.c`
checks the order, the kinds, the borders, the layout and the lock.
