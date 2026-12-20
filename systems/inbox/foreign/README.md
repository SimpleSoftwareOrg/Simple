# inbox.foreign

Foreign catalog of the `inbox` system (scope 15, kinds from 61440).
It lists the entries other systems own that `inbox` receives across the system border.
It lists the owner's entries by pointer and owns none.

| Index | Kind | Entry | Owner |
|---:|---|---|---|
| 0 | `INBOX_FOREIGN_CALL_REQUEST_8` | `call.request_8` | Front `mcp` (serve slot 7) |
| 1 | `INBOX_FOREIGN_ENDPOINTS_VERDICT` | `endpoints.verdict` | Front `mcp` |
| 2 | `INBOX_FOREIGN_PEOPLE_ADDED` | `people.added` | Venue `people` |
| 3 | `INBOX_FOREIGN_PEOPLE_NAMED` | `people.named` | Venue `people` |
| 4 | `INBOX_FOREIGN_PEOPLE_EMAIL_SET` | `people.email_set` | Venue `people` |
| 5 | `INBOX_FOREIGN_PEOPLE_REMOVED` | `people.removed` | Venue `people` |
| 6 | `INBOX_FOREIGN_PEOPLE_OWNERS_SEEDED` | `people.owners_seeded` | Venue `people` |

Every entry is external.
The lock is produced by `python3 -I -B tools/evlock.py write systems/inbox/foreign`.
`tests/inbox_foreign_lock_test.c` checks the order, kinds, borders, layout, and lock.
