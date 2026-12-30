# editorial.posts

Pure state machine and selectors for posts in `systems/posting/editorial`.
It holds no writable static data, performs no I/O, reads no clock, and calls no other system module.
It uses `systems/posting/editorial/catalog` for event layouts and `lib/fmt/sha256` for content hashes.
Stateless value checks, content hashes, transition predicates, and reason text moved to `systems/posting/editorial/posts_checks`.
The state and its selectors are in the helper [`../posts_book`](../posts_book/README.md); `posts.h` includes them.

Design source: [docs/posting/records.md](../../../../docs/posting/records.md).

## Public interface

| Function | Purpose |
|---|---|
| `posts_init` | Clears caller-owned `posts_state` to empty. |
| `posts_content_hash` | Computes the v2 SHA-256 content hash over text, resolved image variant/URL rows, and language. |
| `posts_post_content_hash` | Computes the v2 content hash for a stored post: the base of an approval of version 3. |
| `posts_reason_text` | Maps each `editorial.rejected` reason code (and `0` for ok) to one plain sentence. |
| `posts_create` | Checks creating a new draft (`revision == 1`). |
| `posts_edit` | Checks replacing content on an existing post (`revision + 1`). |
| `posts_approve` | Checks human approval, the content half of the v3 hash, and cut bits for fields used by the draft. |
| `posts_reject` | Checks rejecting a draft with optional note. |
| `posts_withdraw` | Checks withdrawing a draft, stale, approved, or scheduled post with optional note. |
| `posts_mark_stale` | Checks marking a draft, approved, or scheduled post stale (system only). |
| `posts_schedule` | Checks scheduling an approved post or rescheduling a scheduled post (person only). |
| `posts_fold` | Folds one stored `editorial.post_*` event into `posts_state`. |
| `posts_find` | Finds a post entry by `post_id`. |
| `posts_wish_beside` | What a person still wants, seen from a message that is online: nothing, that same text, or a newer one. An approval sets it, a withdrawal ends it; a draft, a stale and a rejected text change nothing. Every row that offers to remove an old message asks it. |
| `posts_text_of` | Returns the stored text slice for a post. |
| `posts_note_of` | Returns the last reject or withdraw note slice for a post. |
| `posts_for_event` | Lists all posts for one calendar `event_id`. |
| `posts_waiting_approval` | Lists drafts and stale posts, oldest first, by page. |
| `posts_approved_or_scheduled` | Lists approved and scheduled posts, oldest first, by page. |
| `posts_why_not_approvable` | Returns `0` if approvable, else an `editorial.rejected` reason code (fail closed if unused mask unknown). |
| `posts_why_not_approvable_for` | Same check using an explicit `posts_cut_check` (`cut_mask`, `used_fields`, `has_used_fields`). |

`posts_module` exposes the `editorial.posts` selector (`ev_module`) folding all six `editorial.post_*` events,
`calendar.event_set`, `calendar.event_images_set`, `editorial.post_images_set` and `editorial.pub_live`, reads `editorial.posts` and `editorial.rules`, and handles:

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
| `editorial.post_images_set` | `editorial.post_stale` for each approved or scheduled post that is not live and loses an address it uses (at most 16) |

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
- `rejected`: `drafted` (system, person), `withdrawn` (system, person). Only a rejected correction is withdrawn: who asks
  (`posting_ask`, `drafting`) first looks whether a message of the post is online, may be online or is being sent.
- `withdrawn`: `drafted` (person).

`worker` actors are refused for every transition.

## Content hash

`posts_content_hash` computes the v2 preimage over text, resolved image variant/URL rows (from
`calendar.event_images_set`, lowest `order` per variant, empty URL when absent), and language:
- `text_digest = SHA-256(text[0..text_bytes))`
- For each image slot `i` in `0..image_count - 1`:
  - `variant_len` is the trimmed ASCII slot length (`0..32`), `url_len` is the resolved URL length (`0..256`).
  - `image_item_i = variant_len_u8 || SHA-256(variant[0..variant_len)) || url_len_le16 || SHA-256(url[0..url_len))`
  - `image_digest_i = SHA-256(image_item_i)` (67-byte preimage keeps stack frames small)
- `images_acc = SHA-256(image_count_u8)`, then for each `i`: `images_acc = SHA-256(images_acc || image_digest_i)`
- `content_hash = SHA-256("POSTHASH\x02" || text_digest || images_acc || image_count_u8 || text_bytes_le16 || lang[0..2))`

`posts_post_content_hash` resolves image URLs from the folded `calendar.event_images_set` table (128-event window,
see "Image table eviction") and calls `posts_content_hash`. A changed URL under the same variant name changes `content_hash` and blocks scheduling until re-approved;
`drafting` marks the post `stale` on the same event.

**Approvals (version 3).** `approve` takes the hash of `shared/posting_approval`, which `show` prints. Its first half covers the
content hash above: `posts_approve` and `posts_fold` check it. Its second half covers the event and the button:
`posts` asks `posting.content` for it before it writes `post_approved` and `post_scheduled`. A v1 or v2 hash is refused.
A stored v2 approval folds as before, and `posting.content` counts it as an older form that opens nothing.
A draft from the system must have an event: only a person's draft may carry the no-event mark.

Legacy v1 logs (recorded before v2 without `"POSTHASH\x02"` or image URLs):
`v1_hash = SHA-256(SHA-256(text[0..text_bytes)) || SHA-256(images[0..image_count * 32)) || image_count_u8 || text_bytes_le16 || lang[0..2))`.
`posts_fold` accepts v1 on stored `editorial.post_approved` events and records `hash_version = 1` so old logs fold to
the same state until the next draft. New approvals via `posts_approve` accept v3 only.

## Pictures of composed posts

A composed post (no-event mark) takes its addresses from `editorial.post_images_set`, kept in a `posting_pictures_book`
(`shared/posting_pictures`: rules, 128 rows, who gives up a row). A stored list computes the hashes of its posts again. `posts_pictures_check`
says beforehand whether a list can be stored.

| Post | What a list with another address does |
|---|---|
| draft, stale | a new hash; the state stays; the old hash approves nothing |
| approved, scheduled | stale at once: a person edits and approves again, also when the old picture comes back |
| a call is on its way | the call keeps the approved address; the post turns stale; the answer is still counted; no approval and no plan is taken before it |
| live | nothing; `is_live` is set by `editorial.pub_live` for the current revision and cleared by the next draft |
| rejected, withdrawn | the state stays |

The same address again changes nothing. When more than 16 posts share one event id, the rest are held back by the approval check before the call.

## Image table eviction

The end of an event is held by `posting_event_times`, which has 512 rows. So a `calendar.event_set` claims no row here, and
an event without images takes no room.

Each row holds the images of one event and `event_end_s`, a copy of its end in whole seconds, 1 to 4,294,967,295 (earlier
and later ends are kept as the nearest of these). A new row takes the end that is already known; a later
`calendar.event_set` changes it. 0 means the end is not known, so the event may still be upcoming.

A full table makes room for the images of an unknown event in this order. "Now" is the last tick's time or a newer record
time seen since, in whole seconds. The module folds `clock.tick` only for this: old records may arrive long after they were made, and without the
tick many events that are over would still look upcoming.
1. The row with the earliest known end before now, ties by lowest event id. An event ending now has not ended. A post does
   not hold the row of an ended event. An arriving ended event takes it only when it ends no earlier.
2. Unless the arriving event has ended, or the record is late and its event is not known to be upcoming: a row whose end is
   not known. First the
   oldest arrival with posts that are all `withdrawn`, `rejected`, or for an event that started before now, then the
   oldest arrival that no post refers to.
3. Otherwise the arriving images are ignored. `unapplied` increments, except for a late record of an ended event. Images
   of a removed event, or of an ended one whose end is no longer held, take no row, not even a free one.

A row whose known end is not past is never evicted, with or without a post. `calendar.event_removed` clears the end when
it is not newer, and frees the row when the images are not newer. `unapplied` also counts a `calendar.event_set` that
`posting_event_times` refuses because all its 512 rows hold upcoming events.

`posts_dates_test` folds the history of 600 events, 25 of them upcoming, in log order and in random orders: all 25 dates
are held. The images are held too when "now" is known first and each event's date comes before its images.

The two facts and the removal may arrive in any order: `posting_event_times` keeps the highest source number of each, and
one with a lower number changes nothing, whatever its time (`posts_history_test`, `posts_order_test`).

The content hashes of the evicted event's posts are computed again without image URLs. An approval that covered an
image address then no longer matches, so that post cannot be scheduled again.

## Cut-field approval rule

Approval is refused with `EDITORIAL_REJECTED_CUT_FIELD` (reason `5`) when a source field used by this draft has its cut
bit set (bits `0..8`: `djs`, `description_en`, `description_bg`, `short_description_en`, `short_description_bg`,
`dress_code`, `dress_code_bg`, `tickets`, `images`). Cut bits for fields the draft does not use do not block approval.
Unknown cut bits (bits `9..15`) fail closed and refuse with reason `5`. When no `used_fields` mask is recorded
(`has_used_fields == 0`), approval fails closed and refuses on any non-zero `cut_mask`.

## Limits and failure cases

- Capacity: `POSTS_CAP` is 2,048 posts (`EDITORIAL_REJECTED_FULL`); `POSTS_EVENTS_CAP` is 128 cached event image tables.
- Text length: `EDITORIAL_TEXT_MAX` is 8,192 bytes (`EDITORIAL_REJECTED_TOO_LONG`).
- Note length: `EDITORIAL_NOTE_MAX` is 512 bytes (`EDITORIAL_REJECTED_TOO_LONG`).
- Images per post: `EDITORIAL_IMAGES_MAX` is 4, 32-byte zero-padded ASCII slots (`a-z`, `0-9`, `-`)
  (`EDITORIAL_REJECTED_TOO_MANY_IMAGES` past 4; invalid slot bytes give `EDITORIAL_REJECTED_BAD_RULE`).
- Channel: 1..16 (`EDITORIAL_REJECTED_BAD_CHANNEL`).
- Cut source fields: see "Cut-field approval rule" above.
- Person 0 on approval, mismatched hash, mismatched revision, invalid brand/kind/lang/origin/reason, or non-zero
  reserved bytes are refused with no partial state change.
- `posts_fold` validates every stored field, transition, revision, and content hash; invalid records are ignored and
  increment `state->unapplied` (saturating at `UINT32_MAX`).
- `yes_person` and `yes_us` say who approved this text and when. They stay when that yes ends (stale, rejected, withdrawn), so a page can say
  whose yes it was; a new text clears them. Only `approver` and `approved_hash` decide whether a post may go out.
- `created_us` and `created_seq` stay at the first draft so edits do not reorder the waiting-for-approval queue.

## State size

- `posts_entry`: 368 bytes (explicitly padded, no implicit padding).
- `posts_event_images`: 4,768 bytes (128 slots in `posts_state`).
- `posts_state`: 19,415,112 bytes (2,048 entries, 2,048 x 8,192 B texts, 2,048 x 512 B notes, 128 image tables, order,
  `count`, `unapplied`, `posting_event_times` of 69,680 B, and `posting_pictures_book` of 155,656 B).
