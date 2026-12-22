# mail.inbox_view

Pure state and view module for people access, read audits, and inbox tool replies in `systems/inbox/mail`.
It holds no writable static data, performs no I/O, reads no blob bytes, and writes no message text.

Design source: [docs/posting/reading.md](../../../../docs/posting/reading.md).

## Selectors and capacities

| Selector | Struct | Bytes | Capacities |
|---|---|---:|---|
| `mail.inbox_roles` | `inbox_view_roles_book` | 20,760 | 128 people, 4 owner emails (3..64 bytes, ASCII case-insensitive) |
| `mail.inbox_access` | `inbox_view_access_book` | 10,256 | 64 responder grants (off by default), 256 erased thread tombstones |
| `mail.inbox_audit` | `inbox_view_audit_book` | 229,416 | 2,048 allowed rows, 2,048 refused rows, 64 single rows/person/day |

Total module state is 260,432 bytes; scratch is 262,432 bytes (261,920-byte blob buffer + 512-byte line buffer).

## Role and grant rules

- `mail.inbox_roles` folds `inbox.foreign` entries 2..6 (`people.added`, `people.named`, `people.email_set`,
  `people.removed`, `people.owners_seeded`) and keeps, per part, the fact with the highest source number (`ev_source_seq`);
  a tie goes to the later delivery; time decides nothing. Removals are tombstones (`active = 0`).
- `mail.access_set` enables or disables a responder grant keyed by `(person, thread_id)`. An all-zero `thread_id`
  grants all non-erased active threads. `end_utc = 0` means no expiry; otherwise `now_utc <= end_utc`.
- `mail.thread_erased` records an erased thread tombstone. Full erased or grant tables refuse new entries
  (incrementing `unapplied`) and never overwrite live entries.
- Missing, expired (all messages in state `removed`), erased, and unpermitted threads produce the byte-identical
  answer `Not found: no such thread.\n`.

## Audit windows and flood cap

- Allowed calls (`outcome = 1`) and non-allowed calls (`outcome = 2..4`) use separate 2,048-row rings.
- Refusals never evict allowed rows.
- For one `(person, utc_day)`, the first 64 refused calls keep individual rows; further refused calls fold
  into one `rest = 1` row with `calls` count, `first_us`, updated `time_us`, and zeroed `thread_id`, `action`, `items`.
- `mail.inbox_viewed` holds metadata only: `conn`, internal `thread_id`, `person`, `items`, `action`, `outcome`,
  `caller`, and header `time_us`. Never message text, sender mark, far-side id, or reply text.

## Inline replies and long-list blobs

- Inline answers stay at or under 50 rows and 24,000 bytes.
- Longer `waiting`, `get`, or `audit` answers emit 1..4 `io.blob_part` records (up to 65,480 bytes each,
  261,920 bytes total) and one `io.blob_close`, then return `blob <64-hex sha256> <bytes> bytes (<shown> of <matching> rows)\n`.
- `get` prints small fields, `person_id=<id>` (`0` when unlinked), blob reference `<64-hex>:<bytes>`, and fate
  (`unknown`, `present`, `removed`). `waiting` prints `linked=yes|no` only (no `person_id`), and shows
  `status=window closed` for a reply failed with the window-closed class.
  A removed message or swept reply prints `fate=removed | blob=none` with no hash. Reply rows also print
  `disclosure_version=<v>`.
- Approving a swept draft prints `The reply draft text has been swept by retention and cannot be approved.\n`.

## Tests

- `tests/inbox_view_roles_test.c`: people folds, tombstones, out-of-order times, owner match, grants, erased threads.
- `tests/inbox_view_audit_test.c`: split windows, 64-row per-person per-day cap, folded count row, ring wrap counts, filters.
- `tests/inbox_view_render_test.c`: waiting ordering, get refs and fates, removed message omits ref, long-list blob ref,
  owner-only and reason sentences, byte-identical not-found answers.
- `tests/inbox_view_answer_refusal_test.c`: error outcomes, owner-only texts, unchanged answers, swept reply, silent action.
- `tests/inbox_view_roles_fold_refusal_test.c`: people fold refusals and catalog layout rejections.
- `tests/inbox_view_owners_fold_refusal_test.c`: owner-seed refusals and catalog layout rejections.
- `tests/inbox_view_access_audit_fold_refusal_test.c`: grant, erasure, and audit refusals, erased table full.
- `tests/inbox_view_verdict_refusal_test.c`: verdict refusals, caller lookups, null arguments, unknown names.
- `tests/inbox_view_fuzz.c`: extreme stored states and arbitrary `mail.inbox_answered` events.
