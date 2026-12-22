# assist.manual

Pure module for manual posting packs in `systems/posting` subsystem `assist` (scope 4).
It holds no writable static data, does no I/O, reads no clock, allocates nothing, and calls no other system module.
It uses `systems/posting/assist/catalog`, `systems/posting/editorial/catalog`, `lib/fmt/post`, and `lib/fmt/sha256`.

Design sources: [docs/posting/records.md](../../../../docs/posting/records.md),
[docs/posting/channels.md](../../../../docs/posting/channels.md), and
[docs/posting/content.md](../../../../docs/posting/content.md).

## Public interface

| Function | Purpose |
|---|---|
| `manual_init` | Clears caller-owned `manual_state` with no open packs and no image base address set. |
| `manual_set_image_base` | Configures the public `https://` base address (at most 256 B) for pack image addresses. |
| `manual_pub_key` | Computes `SHA-256(post_id || revision_le32 || channel)[0..16]`. |
| `manual_url_valid` | Checks URL shape: `https://`, non-empty host, printable ASCII without spaces, max 512 B. |
| `manual_open` | Opens one pack for a due manual publication (`mode == 2`), emitting pack, alert, and wait facts. |
| `manual_pack` | Builds title/body text, ordered image addresses, and checklist codes using `lib/fmt/post`. |
| `manual_record_link` | Records the live `https://` address and person, returning the first link on duplicate calls. |
| `manual_close_unposted` | Closes an open pack without posting, emitting non-retryable `editorial.pub_failed`. |
| `manual_fold` | Folds one stored `assist.manual_*` event with full bounds, shape, and transition checks. |
| `manual_open_count` | Returns the count of currently open packs (`0..64`). |
| `manual_open_list` | Lists open packs oldest first (`due_utc`, then `opened_seq`, then `pub_id`). |
| `manual_pack_of` | Returns the open pack summary for one `pub_id`. |
| `manual_waiting_for_channel` | Returns the count of open packs waiting on one channel (`1..16`). |
| `manual_history_of` | Returns the linked or closed history record for one `pub_id`. |

`manual_module` exposes the `assist.manual` selector (`ev_module`) folding `assist.manual_*`, `editorial.pub_due` (via slot 0),
`assist.clock.tick`, and `assist.clock.wake`. The `editorial.pub_due` handler queues pending due events (`pending_due[64]`) and
emits `assist.clock.wake`; `assist.clock.tick` drains one queued event per tick using `posting.content` to read the approved hash.
No credential, token, secret, or network fetch exists in this module.

## Checklist codes

`manual_pack` returns a closed list of checklist codes in caller-provided storage:

| Code | Name | Meaning |
|---:|---|---|
| 1 | `MANUAL_CHECK_TEXT_PASTED` | Paste every formatted text field into the destination form without changing meaning. |
| 2 | `MANUAL_CHECK_IMAGES_IN_ORDER` | Attach the listed images in the exact order shown (included when at least one image is picked). |
| 3 | `MANUAL_CHECK_DATE_TIME_SET` | Set the event date and time to match the formatted announcement. |
| 4 | `MANUAL_CHECK_LINK_CHECKED` | Open the published post and verify the copied `https://` link before recording it. |

## Rules and state transitions

- Opening: `manual_open` accepts only `EDITORIAL_MODE_MANUAL` (`2`) and emits `assist.manual_opened`,
  `assist.manual_alerted`, and `editorial.pub_waits_person` (`reason = EDITORIAL_WAIT_MANUAL = 1`).
  A second due event for the same `pub_id` (open, linked, or closed) returns `MANUAL_OUTCOME_IGNORED` and emits nothing.
- Pack formatting: `manual_pack` validates that the descriptor matches the pack channel, has `mode == 2`, and is
  enabled. It delegates text, title, and image picking directly to `lib/fmt/post`. When `title_max_chars > 0`, it
  writes two fields (title then body) into `text_buf`; otherwise it writes one field (body).
- Image addresses: when at least one image is picked, `image_base` must be configured and every picked image address
  must match the configured base prefix at a `/` boundary. No address is ever invented. Callers supply
  `picked`/`picked_cap` (`post_image_choice` scratch, at least the descriptor's effective `image_max`) in
  `manual_pack_buf`.
- Recording a link: `manual_record_link` accepts only an `https://` address with a host, no spaces or control bytes,
  and length `<= 512`. It emits `assist.manual_link_recorded` and `editorial.pub_live`
  (`actor = EDITORIAL_PUB_ACTOR_PERSON = 2`, `confirmed = 0`). A second valid link for the same `pub_id` returns
  `MANUAL_OUTCOME_DUPLICATE`, emits nothing, and copies the first recorded link into `answer`.
- Closing unposted: `manual_close_unposted` requires a valid close reason (`1..5`) and an open pack. It emits
  `assist.manual_closed` and `editorial.pub_failed` (`actor = EDITORIAL_PUB_ACTOR_PERSON = 2`, `outcome = 0`,
  `retryable = 0`, tail holding the close reason code).
- No expiry: open packs never fail, close, or become due again by time alone.

## Close reason codes

| Code | Constant | Tail text |
|---:|---|---|
| 1 | `ASSIST_MANUAL_CLOSE_CANCELLED` | `manual_cancelled` |
| 2 | `ASSIST_MANUAL_CLOSE_SKIPPED` | `manual_skipped` |
| 3 | `ASSIST_MANUAL_CLOSE_WRONG_CHANNEL` | `manual_wrong_channel` |
| 4 | `ASSIST_MANUAL_CLOSE_DUPLICATE` | `manual_duplicate` |
| 5 | `ASSIST_MANUAL_CLOSE_OTHER` | `manual_other` |

## Limits and failure cases

- Open packs cap: `64` (`ASSIST_REJECTED_FULL`); the publication remains due.
- History cap: `4,096` linked or closed packs; oldest entry evicted when full.
- Recorded link length: `1..512` bytes, printable non-space ASCII (`0x21..0x7E`), `https://` scheme with host.
- Image base length: `1..256` bytes, same shape rules as recorded links.
- State size: `manual_state` is `2,270,568` bytes (`<= EV_MAX_STATE_BYTES`).
- `manual_fold` checks every stored field, reserved byte, tail length sum, URL shape, and state transition; invalid
  records are ignored and increment `unapplied` (saturating at `UINT32_MAX`).

## Tests

- `manual_open_test`, `manual_pack_test`, `manual_link_test`, `manual_select_test`: public requests, pack formatting,
  and selector behaviour.
- `manual_refusal_key`, `manual_refusal_open`, `manual_refusal_link_close`, `manual_refusal_pack_input`,
  `manual_refusal_pack_images`, `manual_refusal_pack_text`, `manual_refusal_fold_shape`,
  `manual_refusal_fold_opened`, `manual_refusal_fold_alerted`, `manual_refusal_fold_link`,
  `manual_refusal_fold_closed`, `manual_refusal_on`, `manual_refusal_select`: one case for each refusal, with guards
  that show nothing is written past the refusal or past the caller's buffer.
- `manual_fuzz`: stored-event and request fuzzer.
