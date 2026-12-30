# screens.foreign

Foreign catalog of the `screens` system (scope 15, kinds from 61440).
It lists the entries other systems own that `screens` receives across the system border.
It lists the owner's entries by pointer and owns none.

| Index | Kind | Entry | Owner |
|---:|---|---|---|
| 0 | `SCREENS_FOREIGN_CALL_REQUEST_9` | `call.request_9` | Front `mcp` (serve slot 8) |
| 1 | `SCREENS_FOREIGN_ENDPOINTS_VERDICT` | `endpoints.verdict` | Front `mcp` |
| 2 | `SCREENS_FOREIGN_PEOPLE_ADDED` | `people.added` | Venue `people` |
| 3 | `SCREENS_FOREIGN_PEOPLE_NAMED` | `people.named` | Venue `people` |
| 4 | `SCREENS_FOREIGN_PEOPLE_EMAIL_SET` | `people.email_set` | Venue `people` |
| 5 | `SCREENS_FOREIGN_PEOPLE_REMOVED` | `people.removed` | Venue `people` |
| 6 | `SCREENS_FOREIGN_PEOPLE_OWNERS_SEEDED` | `people.owners_seeded` | Venue `people` |

Every entry is external.
The lock is produced by `python3 -I -B tools/evlock.py write systems/screens/foreign`.
`tests/screens_foreign_lock_test.c` checks the order, kinds, borders, layout, and lock.
