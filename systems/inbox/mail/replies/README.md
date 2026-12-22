# mail.replies

Pure state module for reply drafts, human approvals, answer windows, and sender outcomes in `systems/inbox/mail`.
It holds no writable static data, performs no I/O, reads no clock, and calls no other module.
Argument-only rules (field checks, state moves, reason texts, id derivation, saturating time, windows) live in `systems/inbox/mail/reply_rules`.
Only the helper uses `lib/fmt/sha256` to derive deterministic reply ids.

Design source: [docs/posting/reading.md](../../../../docs/posting/reading.md) and
[docs/posting/publish.md](../../../../docs/posting/publish.md).

## Identity and recipient binding

- `reply_id` is the first 16 bytes of `SHA-256(thread_id[16] || nonce[16])`.
- Repeating `mail.reply_draft` with the same `(thread_id, nonce)` is an idempotent no-op.
- Reply text is referenced only by `text_hash[32]` and `text_bytes` (`0..1048576`). No text byte enters any event.
- A thread's `recipient_mark_hash` is captured from the first `mail.message_received` fact for that thread.
- Later inbound facts for the same thread update `last_inbound_utc` and recent message ids but never overwrite
  `recipient_mark_hash`.
- No request entry carries a recipient mark or channel field. `mail.reply_draft` takes `thread_id` only.
- Folding `mail.reply_drafted` and `mail.reply_ready` verifies that `recipient_mark_hash` matches the thread slot.

## Author kind and disclosure flag

- `author_kind` is closed: `person` (1, requires `person >= 1`) or `model` (2, requires `person == 0`).
- A `model` draft sets `disclosure = 1`, `model_drafted = 1`, and `disclosure_version = 1`.
- A `person` draft sets `disclosure = 0`, `model_drafted = 0`, and `disclosure_version = 0`.
- `mail.reply_edit` and `mail.reply_rewrite` never clear `disclosure`, `model_drafted`, or `disclosure_version`:
  once a reply came from a model, every later revision and approval carries them until the reply is withdrawn and a
  new reply is drafted by a person from nothing.
- `mail.reply_edit` has no `disclosure` field. `mail.reply_rewrite` requires `person >= 1` and a `text_hash`
  different from the current revision, and creates `revision + 1` with `author_kind = person` while preserving
  `disclosure`, `model_drafted`, and `disclosure_version`.
- Approval (`mail.reply_approve`, `mail.reply_approved`, `mail.reply_ready`) checks that `disclosure == model_drafted`
  and `disclosure_version != 0` when `model_drafted == 1`.

## Retention sweep

- Time arrives only in `clock.tick` (`at_s`) and event headers (`time_us`), using the same mechanism as
  `mail.messages` (`MAIL_REPLIES_SWEEP_MAX = 32` `mail.message_removed` emissions per tick, oldest deadline first,
  tie-break `reply_id`).
- Unapproved drafts (`drafted`): swept `7` days after `created_utc` (`reason = 1`), or immediately on approve (any
  other unswept `drafted` reply on the same thread, `reason = 2`), withdraw (`reason = 2`), or thread dismiss/expire
  (`mail.message_dropped`/`mail.message_removed` clearing the thread's last unanswered message, or
  `mail.thread_erased`, marked `sweep_due = 1` and swept on the next tick).
- Approved, ready, sent, failed, and unknown replies: swept `90` days after `approved_utc` (`reason = 2`, falling
  back to `closed_utc` or `created_utc` if `approved_utc <= 0`). `approved_utc` is used rather than `sent_utc`
  because outbound sending does not exist yet and `approved_utc <= sent_utc` is always the earlier safe bound.
- `mail.retention_set` may shorten these deadlines per channel (drafts use `min(closed_days, open_days, 7)`; approved
  replies use `open_days` when `open_days < 30`, else `90`) and never lengthens them beyond `7` or `90` days.
- Folding `mail.message_removed` matching a `reply_id` sets `swept = 1`, records `text_hash` and `approved_hash` in
  `removed_hashes` (`MAIL_REPLIES_REMOVED_HASHES_CAP = 1024`), zeroes `recipient_mark_hash`, and keeps hashes,
  lengths, flags, revision, and `disclosure_version`.
- Editing or rewriting a live reply also records the replaced `text_hash` and `approved_hash` in `removed_hashes`.
- Approving, editing, or rewriting a swept reply is refused with `BAD_TRANSITION` (9).
- `mail_replies_blob_fate` returns `0` unknown, `1` present (held by any unswept reply), or `2` removed (only in the
  removed ring).
- Old stored logs without `clock.tick` fold to the same state with `model_drafted` derived from `disclosure` and
  `disclosure_version = 1` when `disclosure != 0`. On the first tick after startup, all overdue drafts, withdrawn
  replies, and overdue approved replies are swept at most `32` per tick so startup is never blocked.

## States and transitions

States: `empty` (0), `drafted` (1), `approved` (2), `ready` (3), `sent` (4), `failed` (5), `unknown` (6),
`withdrawn` (7).

- `drafted` -> `drafted` (edit, rewrite), `approved` (person approve), `withdrawn` (person).
- `approved` -> `drafted` (edit, rewrite; clears approval), `ready` (emitted with approval), `withdrawn` (person).
- `ready` -> `drafted` (edit, rewrite; clears approval), `approved` (unsupported channel via
  `mail.reply_unsupported`; clears in-flight mark), `sent` (sender), `failed` (sender), `unknown` (sender),
  `withdrawn` (person).
- `failed` -> `drafted` (edit, rewrite), `approved` (person approve), `withdrawn` (person).
- `unknown` -> `sent` or `failed` via `mail.reply_resolve_unknown` (person only). Never made `ready` directly.
- `sent` and `withdrawn` are closed and terminal.

Approving emits `mail.reply_approved` and `mail.reply_ready` in the same step when all checks pass.
When `mail.reply_sent` arrives (or `mail.reply_resolve_unknown` resolves as `sent`), the module emits
`mail.mark_answered` for up to 8 newest unanswered inbound messages of the thread received at or before `approved_utc`.
`mail.messages` decides whether each `mail.mark_answered` succeeds.

## Answer window

- Each channel has a configurable `window_s` (`0..31536000`) set by `mail.set_answer_window`.
- `0` means no limit. Because `reading.md` names no numeric channel window, every channel defaults to `0`.
- For `window_s > 0`, `channel_close = last_inbound_utc + window_s` (saturating at `INT64_MAX`).
- Each thread also records the latest inbound message's `window_closes_utc` folded from `mail.receive_window`.
- Approval is refused when either limit is passed (`now_utc >= limit`). If both are passed, the earlier limit wins.
- Channel refusal emits `mail.reply_rejected` with `reason = 12` and `detail_utc = channel_close`.
- Record refusal emits `mail.reply_rejected` with `reason = 17` and `detail_utc = record_close`.
- Old logs without `mail.receive_window` leave `has_record_close = 0` and enforce only the channel setting.

## Rejection reason codes

| Code | Name | Sentence |
|---:|---|---|
| 1 | `FULL` | The replies table has 256 open replies and cannot accept another draft. |
| 2 | `NOT_FOUND` | The reply id does not exist in the replies state. |
| 3 | `THREAD_UNKNOWN` | The thread id has no recorded inbound message and recipient mark. |
| 4 | `BAD_INPUT` | The request carries an invalid field value or non-zero reserved bytes. |
| 5 | `BAD_HASH` | The hash field is all zeroes or malformed. |
| 6 | `BAD_CHANNEL` | The channel number is outside 1 to 16. |
| 7 | `BAD_AUTHOR` | The author kind must be person or model. |
| 8 | `PERSON_REQUIRED` | A person identifier greater than zero is required for this action. |
| 9 | `BAD_TRANSITION` | The reply cannot make that state transition from its current state. |
| 10 | `HASH_MISMATCH` | The approved hash or revision does not match the current draft. |
| 11 | `SAME_HASH` | A person rewrite must change the text hash; disclosure stays set on model drafts. |
| 12 | `WINDOW_CLOSED` | The channel answer window for this thread has already closed. |
| 13 | `IN_FLIGHT` | Another reply for this thread is already ready and in flight. |
| 14 | `UNKNOWN_LOCKED` | A reply with unknown outcome cannot be made ready until a person resolves it. |
| 15 | `BAD_WINDOW` | The answer window exceeds the allowed maximum of 31536000 seconds. |
| 16 | `DUPLICATE` | A reply with this thread and nonce already exists. |
| 17 | `RECORD_WINDOW_CLOSED` | The far-side answer window for this record has already closed. |

## Send failure classes

- `mail.reply_failed` carries reasons `1..4` (`refused`, `unreachable`, `bad config`, `not sent`) and
  `mail.reply_failed_too_long` carries `5`. `mail.reply_failed_window_closed` carries `6` (`window closed`).
- All three fold a `ready` reply to `failed` with the reason recorded in `fail_reason`.

## Capacities and eviction

- `MAIL_REPLIES_CAP = 256` replies (at most 256 open replies), `MAIL_REPLIES_SWEEP_MAX = 32` removals per tick,
  `MAIL_REPLIES_REMOVED_HASHES_CAP = 1024` removed hashes.
- `MAIL_REPLIES_THREADS_CAP = 256` tracked threads, `MAIL_REPLIES_MARK_BATCH = 8` recent messages per thread.
- `mail_replies_book` is 254,312 bytes (`mail_reply_slot` 224 B, `mail_reply_thread_slot` 640 B, `mail_reply_inbound_ref` 64 B,
  `mail_reply_pending_ext` 72 B, window slot 8 B, retention slot 8 B, removal item 64 B).
- At most one reply per thread may be in state `ready` (in flight) at a time.
- When the table is full, a new draft evicts the oldest closed reply (`sent` or `withdrawn` by `closed_utc`, tie-break
  `reply_id`), or else the oldest swept reply. If all 256 slots are open and unswept, the new draft is refused with
  `FULL` (1).
- When tracked threads are full, only threads with zero open replies are eligible for eviction (oldest first).

## Selectors

- `mail_replies_find` — look up one reply by `reply_id`.
- `mail_replies_find_thread` — look up one thread's recorded mark, last inbound time, and recent message refs.
- `mail_replies_waiting_approval` — list replies in state `drafted`, oldest first.
- `mail_replies_for_thread` — list one thread's replies oldest first.
- `mail_replies_in_flight` — return the single `ready` reply for one thread, or `NULL`.
- `mail_replies_window_s` and `mail_replies_window_closes_utc` — effective window and close time for a thread.
- `mail_replies_deadline` — compute a reply's retention deadline and removal reason.
- `mail_replies_removal_queue` — list unswept replies due at `now_utc`, oldest deadline first.
- `mail_replies_blob_fate` — report `0` unknown, `1` present, or `2` removed for a reply blob hash.

## Tests

- `tests/replies_state_test.c` — draft, approval, send, edit, withdraw, answer, refold and selector flows.
- `tests/replies_policy_test.c` — answer windows, disclosure sticking and recipient binding.
- `tests/replies_capacity_test.c` — pinned limits and sizes, full table, eviction and window bounds.
- `tests/replies_retention_test.c` — draft and approved sweeps, superseded drafts, withdrawn and erased threads.
- `tests/replies_refusal_request_test.c` — draft and edit request refusals and the duplicate no-op.
- `tests/replies_refusal_rewrite_test.c` — rewrite request refusals.
- `tests/replies_refusal_decision_test.c` — approve and withdraw request refusals.
- `tests/replies_refusal_window_test.c` — resolve, window setting and reply-sent request refusals.
- `tests/replies_refusal_fold_test.c` — thread, message and removed-event fold refusals.
- `tests/replies_refusal_receive_test.c` — receive message, receive window and answer-window setting fold refusals.
- `tests/replies_refusal_settings_test.c` — retention setting and thread erase fold refusals.
- `tests/replies_refusal_fold_reply_test.c` — drafted, edited, rewritten and withdrawn fold refusals.
- `tests/replies_refusal_ready_test.c` — approved and ready fold refusals.
- `tests/replies_refusal_outcome_test.c` — unsupported and sent fold refusals.
- `tests/replies_refusal_fail_test.c` — failed, unknown and resolved fold refusals.
- `tests/replies_refusal_selector_test.c` — selector argument refusals and defensive bounds.
- `tests/replies_fuzz.c` — fuzz target for stored records, requests and selectors.
