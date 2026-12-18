# house.cases catalog

The catalog of the `cases` subsystem of `house` (system 6, slot 2; feature plan R-10, F536). Scope 2, kinds from 8,192.
F536 declares the kinds of the case files themselves, so F537 (entries, actions, outcomes, profiles, bans) and F538 (audit,
erase) add modules, not kinds. F540 (uploaded files) appends 17 to 20 and the library `upload`. The binding design is
`design-r10-access.md` with the owner decision of 2026-12-14: cases are kept indefinitely, nothing is deleted or
anonymised automatically, profiles hold aliases (never real names), access is owners only with per-case grants, and every
view, change and export is audited.

| Index | Kind | Entry | Use | Fixed part | Tail (most) |
|---|---|---|---|---|---|
| 0 | `CASES_CASE_SET` 8192 | `cases.case_set` | consumed (`cases.keep`) | 48 | title and description: 16,160 |
| 1 | `CASES_RELATED` 8193 | `cases.related` | recorded only | 16 | none |
| 2 | `CASES_PERSON_SET` 8194 | `cases.person_set` | recorded only | 32 | alias, description, contacts: 4,064 |
| 3 | `CASES_PERSON_ROLE` 8195 | `cases.person_role` | recorded only | 16 | none |
| 4 | `CASES_ENTRY_ADDED` 8196 | `cases.entry_added` | recorded only | 56 | text: 32,000 |
| 5 | `CASES_ACTION_SET` 8197 | `cases.action_set` | recorded only | 24 | what: 500 |
| 6 | `CASES_ACTION_DONE` 8198 | `cases.action_done` | recorded only | 16 | result: 2,000 |
| 7 | `CASES_OUTCOME_SET` 8199 | `cases.outcome_set` | recorded only | 104 | authority and reference: 320 |
| 8 | `CASES_ACCESS_SET` 8200 | `cases.access_set` | consumed (`cases.keep`) | 20 | none |
| 9 | `CASES_VIEWED` 8201 | `cases.viewed` | recorded only (F538 folds it) | 32 | none |
| 10 | `CASES_ERASED` 8202 | `cases.erased` | consumed (`cases.keep`) | 16 | reason: 512 |
| 11 | `CASES_EXPORTED` 8203 | `cases.exported` | recorded only | 48 | none |
| 12 to 16 | 8204 to 8208 | `clock.tick`, `call.asked`, `call.reply`, `declare.row`, `clock.wake` | library | | |
| 17 | `CASES_MEDIA_SET` 8209 | `cases.media_set` | consumed (`cases.media`) | 56 | the SHA-256 of each 1 MiB part: 2,048 |
| 18 | `CASES_MEDIA_SEEN` 8210 | `cases.media_seen` | consumed (`cases.media`, `cases.audit`) | 24 | none |
| 19 | `CASES_UPLOAD_OPENED` 8211 | `cases.upload_opened` | consumed (`cases.media`) | 32 | none |
| 20 | `CASES_RIGHTS_CHANGED` 8212 | `cases.rights_changed` | consumed (`cases.gate`) | 8 | none |
| 21 to 27 | 8213 to 8219 | `upload.asked`, `upload.finished`, `upload.answer`, `upload.serve`, `upload.sent`, `upload.revoked`, `upload.sweep` | library | | |
| 28 | `CASES_ARTICLE_UPLOAD` 8220 | `cases.article_upload` | consumed (`cases.media`) | 32 | none |
| 29 | `CASES_MEDIA_REMOVED` 8221 | `cases.media_removed` | consumed (`cases.media`, `cases.gate`), external | 12 | none |
| 30 | `CASES_UPLOAD_ARTICLE_ASKED` 8222 | `upload.article_asked` | library | | |

Libraries: `clock`, `call`, `declare`, `upload`. Every own entry is internal. A fixed part with a tail is a multiple of 8
(`evcat`), so `case_set` and `erased` carry five reserved bytes. `use` and `border` are not part of an entry's hash, so
F537 and F538 may fold the recorded-only kinds without a new entry.

## Fields and bounds

Every id (`case_id`, `profile`, `other`, `entry`, `action`, `target`, a photo or media id) and every person (`editor`,
`assignee`, `recorder`, `person`, a directory person of Venue `people`) is 1..4,294,967,295; 0 means none where a field is
optional. Days are local days 10,957..47,481 (2000-01-01..2099-12-31), 0 for none. Every `reserved` byte is zero.

| Entry | Fields |
|---|---|
| `case_set` | `case_id` (random), `number` 2,000,001..2,099,999 (year × 1,000 + 1..999, shown `YYYY-nnn`), `editor`, `assignee` (0 none), `night` (0 none), `status` 1 open, 2 investigating, 3 decided, 4 closed, `place` 1 inside, 2 outside, `reason` 1 legal evidence (the default), 2 stated by an owner, `event` u8[16] (the calendar event id, zero for none), `title_bytes` 1..160, `description_bytes` 0..16,000 |
| `related` | `case_id`, `other`, `editor`, `related` 0 unlinked, 1 linked |
| `person_set` | `profile`, `editor`, `photos` u32[4], `alias_bytes` 1..64, `description_bytes` 0..3,000, `contacts_bytes` 0..1,000, `photo_count` 0..4; an alias, never a real name |
| `person_role` | `case_id`, `profile`, `editor`, `role` 0 none (removed), 1 subject, 2 victim, 3 witness, 4 reporter, 5 staff |
| `entry_added` | `at_us` (when it happened; the head's time is when it was recorded), `case_id`, `entry`, `recorder`, `media` u32[8], `text_bytes` 0..32,000, `source` 1 staff, 2 guest, 3 camera, 4 authority, 5 other, `media_count` 0..8 |
| `action_set` | `case_id`, `action`, `editor`, `assignee`, `due` (0 none), `what_bytes` 1..500 |
| `action_done` | `case_id`, `action`, `editor`, `result_bytes` 0..2,000, `done` 0 reopened, 1 done |
| `outcome_set` | `case_id`, `profile`, `editor`, `photo` (the ban photo for the door), `ban_from`, `ban_to`, `day`, `authority_bytes` 0..160, `reference_bytes` 0..160, `outcome` 0 withdrawn, 1 talked, 2 warned, 3 banned, 4 reported, `ban_scope` 0 none, 1 all events, 2 the series named, `series_count` 0..4, `series` u8[64] (four 16-byte series ids) |
| `access_set` | `case_id`, `person`, `editor`, `end_day` (the last day of access, 0 none), `level` 0 revoked, 1 view, 2 contribute |
| `viewed` | `conn`, `person` (the caller), `case_id`, `profile`, `items` (rows shown), `action` 1..20 (`house_access`'s case actions), `outcome` 1 allowed, 2 refused, 3 not found, 4 invalid arguments, `caller` 1..3 (the ticket's class) |
| `erased` | `target`, `editor`, `target_kind` 1 case, 2 profile, `reason_bytes` 1..512 |
| `exported` | `case_id`, `editor`, `bytes` 1..16,777,216, `hash` u8[32] (the export file's SHA-256 under `<data>/media`) |
| `media_set` | a stored file: `bytes`, `media` (its number, also the upload's), `owner` and `owner_kind` (what it belongs to, 1 a case), `editor`, `scope` (3 the case's readers), `type` (the handler's checked content type: 1..5, or 7 for a .mov; 6 is an export and never a case's file), `parts` 1..64, `hash` u8[32] of the whole file |
| `media_seen` | one answered request for a file: `conn`, `person` (0 when the email names nobody or two people), `media`, `owner`, `owner_kind`, `act` 1 open, 2 done, 3 store, 4 get, 5 export, 6 original, `why` 1 allowed, 2 no such file, 3 no access, 4 erased, 5 no person, 6 two people, 7 full, 8 invalid, 9 not stored |
| `upload_opened` | a started upload: `conn`, `bytes` announced, `upload`, `owner`, `person`, `owner_kind`, `scope`, `kind` 1 image, 2 video, `parts` |
| `article_upload` | a started upload for a know-how article (F535): `conn`, `bytes` announced, `upload`, `article`, `person`, `kind` 1 image, 2 video, `parts` |
| `media_removed` | a file taken out of a know-how article (F535): `media`, `article`, `editor`. Its parts go unless another file has the same content |
| `rights_changed` | `case_id` (0 any), `person` (0 any): access may have shrunk while somebody is downloading |

`at_us` is not bounded in the lock: C17 cannot write a 64-bit bound constant in the field rows.

## Rulings and choices (F536)

- Ids are random, drawn from a seed mixed with each `case_set`'s sequence number and with `rt.started` (the know-how
  pattern); the record head has no hash chain, so the seed follows the log instead.
- The case number counts up within a year from the newest number of that year; the 1,000th case of a year is refused.
- No content goes into a notification: no kind here is routed out but `call.reply` and `declare.row`.
- `notify.raise` from House is appended to `house.foreign` with its route by the first task that raises one: F537 did,
  for `cases.due` (index 17, routed House to Front). The raise carries no case content.
- F537 folds `related`, `person_set`, `person_role`, `entry_added`, `action_set`, `action_done` and `outcome_set` in
  `cases.file` without a new kind or a changed entry.
- The case export is its own change after F540, with the kinds it needs; `cases.exported` waits for it.
- `rights_changed` exists because a handler runs before the folds of its own event: the recheck must see the new rights.

The lock is produced by `python3 -I -B tools/evlock.py write systems/house/cases/catalog`.

## The tool table

`cases_table` (17 rows, `cases_rows`): `open_case`, `get_case` (read only), `list_cases` (read only), `grant_case_access`,
`revoke_case_access`, `get_cases_status` (read only), and from F537 `set_case_person`, `get_case_person` (read only),
`list_case_people` (read only), `set_case_role`, `relate_cases`, `add_case_entry`, `list_case_entries` (read only),
`set_case_action`, `complete_case_action`, `set_case_outcome` and `list_case_bans` (read only). Their argument schemas are
in `cases_schemas.c`. Front runs them as the family `cases` (order 17) with the actions `open`, `get`, `list`, `grant`,
`revoke`, `status`, `set_person`, `person`, `people`, `role`, `relate`, `entry`, `entries`, `action`, `done`, `outcome`
and `bans`.

## Tests

`cases_lock_test` (the lock against the catalog), `cases_entries_test` (the order, the libraries, each own entry's size,
use and largest payload, the table, the text limits, every value bound by value).
