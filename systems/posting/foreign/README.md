# posting.foreign catalog

The foreign catalog of the `posting` system (scope 15, kinds from 61440).
It lists the external Venue `calendar` event facts that `systems/posting` receives across the system border,
the `call.request_7` and `endpoints.verdict` entries needed to declare tools and unwrap calls,
the 4 Venue `people` entries needed for active-owner checks in setup modules,
and the inbox `mail.waiting_for_posting` entry for the owner-only waiting-all messages group.
It lists the owner's entries by pointer, owns none, and carries the owner's lock lines.
No subsystem catalog of `posting` lists these entries.

| Index | Kind | Entry | Use |
|---:|---|---|---|
| 0 | `POSTING_FOREIGN_CALENDAR_EVENT_SET` | `calendar.event_set` | event created, changed, published, cancelled, or hidden |
| 1 | `POSTING_FOREIGN_CALENDAR_EVENT_NAMED` | `calendar.event_named` | event display name (up to 56 B) |
| 2 | `POSTING_FOREIGN_CALENDAR_EVENT_SLUGGED` | `calendar.event_slugged` | event slug (up to 56 B) |
| 3 | `POSTING_FOREIGN_CALENDAR_EVENT_REMOVED` | `calendar.event_removed` | event removed from calendar |
| 4 | `POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET` | `calendar.event_content_set` | DJs, descriptions, dress code, and text cut bits |
| 5 | `POSTING_FOREIGN_CALENDAR_EVENT_TICKETS_SET` | `calendar.event_tickets_set` | ticket tiers and ticket cut bit |
| 6 | `POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET` | `calendar.event_images_set` | image variants, order, public HTTPS URLs, and cut bit |
| 7 | `POSTING_FOREIGN_CALL_REQUEST_7` | `call.request_7` | MCP tool call routed into `posting` |
| 8 | `POSTING_FOREIGN_ENDPOINTS_VERDICT` | `endpoints.verdict` | endpoint table verdict for declared rows |
| 9 | `POSTING_FOREIGN_PEOPLE_ADDED` | `people.added` | person added with email and active flag |
| 10 | `POSTING_FOREIGN_PEOPLE_EMAIL_SET` | `people.email_set` | person email updated |
| 11 | `POSTING_FOREIGN_PEOPLE_REMOVED` | `people.removed` | person deactivated |
| 12 | `POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED` | `people.owners_seeded` | seeded owner email allowlist (1..4) |
| 13 | `POSTING_FOREIGN_MAIL_WAITING_FOR_POSTING` | `mail.waiting_for_posting` | waiting inbox summary snapshot |

Every listed entry is `EV_EXTERNAL` in its owner catalog (`calendar`, `people`, `call`, `endpoints`, or `inbox.mail`).
Applications wiring `posting_system` must route the 4 `people.*` entries from `venue.people` and the 1
`mail.waiting_for_posting` entry from `inbox.mail`.
`posting_system` sets `.foreign` to `&posting_foreign`.

## Files

| File | Content |
|---|---|
| `posting_foreign.h`, `posting_foreign.c` | kind names and catalog descriptor |
| `posting_foreign.lock` | produced by `python3 -I -B tools/evlock.py write systems/posting/foreign` |
| `tests/posting_foreign_lock_test.c` | layout check and lock check through `lib/rt/evcat` |
| `tests/posting_foreign_entries_test.c` | name, scope, count, owner pointers, kinds, borders, and lock hashes |
