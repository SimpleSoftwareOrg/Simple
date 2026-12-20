# editorial.posts

Pure state machine and selectors for posts in `systems/posting/editorial`.
It holds no writable static data, performs no I/O, reads no clock, and calls no other system module.
It uses `systems/posting/editorial/catalog` for event layouts and `lib/fmt/sha256` for content hashes.

Design source: [docs/posting/records.md](../../../../docs/posting/records.md).

## Public interface

| Function | Purpose |
|---|---|
| `posts_init` | Clears caller-owned `posts_state` to empty. |
| `posts_content_hash` | Computes the SHA-256 content hash over text, image variant names, and language. |
| `posts_reason_text` | Maps each `editorial.rejected` reason code (and `0` for ok) to one plain sentence. |
| `posts_create` | Checks creating a new draft (`revision == 1`). |
| `posts_edit` | Checks replacing content on an existing post (`revision + 1`). |
| `posts_approve` | Checks human approval, hash match, and `cut_mask == 0`. |
| `posts_reject` | Checks rejecting a draft with optional note. |
| `posts_withdraw` | Checks withdrawing a draft, stale, approved, or scheduled post with optional note. |
| `posts_mark_stale` | Checks marking a draft, approved, or scheduled post stale (system only). |
| `posts_schedule` | Checks scheduling an approved post or rescheduling a scheduled post (person only). |
| `posts_fold` | Folds one stored `editorial.post_*` event into `posts_state`. |
| `posts_find` | Finds a post entry by `post_id`. |
| `posts_text_of` | Returns the stored text slice for a post. |
| `posts_note_of` | Returns the last reject or withdraw note slice for a post. |
| `posts_for_event` | Lists all posts for one calendar `event_id`. |
| `posts_waiting_approval` | Lists drafts and stale posts, oldest first, by page. |
| `posts_approved_or_scheduled` | Lists approved and scheduled posts, oldest first, by page. |
| `posts_why_not_approvable` | Returns `0` if approvable, else an `editorial.rejected` reason code. |

`posts_module` exposes the `editorial.posts` selector (`ev_module`) folding all six `editorial.post_*` events, reads
`editorial.posts` and `editorial.rules`, and handles:

| Request | Emits |
|---|---|
| `editorial.draft_wanted` | `editorial.post_drafted` or `editorial.rejected` (via `posts_create`) |
| `editorial.edit_wanted` | `editorial.post_drafted` or `editorial.rejected` (via `posts_edit`) |
| `editorial.approve_wanted` | `editorial.post_approved` or `editorial.rejected` (via `posts_approve` and `rules_check_post_text`) |
| `editorial.reject_wanted` | `editorial.post_rejected` or `editorial.rejected` (via `posts_reject`) |
| `editorial.withdraw_wanted` | `editorial.post_withdrawn` or `editorial.rejected` (via `posts_withdraw`) |
| `editorial.stale_wanted` | `editorial.post_stale` or `editorial.rejected` (via `posts_mark_stale`) |
| `editorial.schedule_wanted` | `editorial.schedule_checked` or `editorial.rejected` (via `posts_schedule`) |
| `editorial.pub_due_wanted` | `editorial.pub_due_checked` or `editorial.rejected` (checks post state) |

At approval, `posts` reads `editorial.rules` and calls `rules_check_post_text`; a restricted term, forbidden price, or
invalid UTF-8 refuses approval with `editorial.rejected` (`EDITORIAL_REJECTED_BAD_RULE`).
Handler scratch (`posts_scratch`) is provided by the runtime via `ev_scratch`.

## Post state transitions

Every transition follows the Post state table in `docs/posting/records.md`:

- `draft`: `drafted` (system, person), `stale` (system), `approved` (person), `rejected` (system, person),
  `withdrawn` (system, person).
- `stale`: `drafted` (system, person), `withdrawn` (system, person).
- `approved`: `scheduled` (system, person), `stale` (system), `withdrawn` (system, person).
- `scheduled`: `scheduled` (person), `stale` (system), `withdrawn` (system, person).
- `rejected`: `drafted` (system, person).
- `withdrawn`: `drafted` (person).

`worker` actors are refused for every transition.

## Content hash

`posts_content_hash` computes:
- `text_digest = SHA-256(text[0..text_bytes))`
- `images_digest = SHA-256(images[0..image_count * 32))`
- `content_hash = SHA-256(text_digest || images_digest || image_count || text_bytes_le16 || lang[0..2))`

The two-level digest keeps stack frames small without allocation or scratch buffers while binding every byte and
length unambiguously. Resolved image URLs from `venue.calendar_content` are outside this module and arrive when
`drafting` and `schedule` are wired.

## Limits and failure cases

- Capacity: `POSTS_CAP` is 2,048 posts (`EDITORIAL_REJECTED_FULL`).
- Text length: `EDITORIAL_TEXT_MAX` is 8,192 bytes (`EDITORIAL_REJECTED_TOO_LONG`).
- Note length: `EDITORIAL_NOTE_MAX` is 512 bytes (`EDITORIAL_REJECTED_TOO_LONG`).
- Images per post: `EDITORIAL_IMAGES_MAX` is 4, 32-byte zero-padded ASCII slots (`a-z`, `0-9`, `-`)
  (`EDITORIAL_REJECTED_TOO_MANY_IMAGES` past 4; invalid slot bytes give `EDITORIAL_REJECTED_BAD_RULE`).
- Channel: 1..16 (`EDITORIAL_REJECTED_BAD_CHANNEL`).
- Cut source fields: `cut_mask != 0` on approval returns `EDITORIAL_REJECTED_CUT_FIELD`.
- Person 0 on approval, mismatched hash, mismatched revision, invalid brand/kind/lang/origin/reason, or non-zero
  reserved bytes are refused with no partial state change.
- `posts_fold` validates every stored field, transition, revision, and content hash; invalid records are ignored and
  increment `state->unapplied` (saturating at `UINT32_MAX`).
- `created_us` and `created_seq` stay at the first draft so edits do not reorder the waiting-for-approval queue.

## State size

- `posts_entry`: 344 bytes (explicitly padded, no implicit padding).
- `posts_state`: 18,530,312 bytes (2,048 entries, 2,048 x 8,192 B texts, 2,048 x 512 B notes, `count`, `unapplied`).
