# mail.inbox_ask

Pure tool-handling module for people using `systems/inbox/mail`.
It holds no writable static data, performs no I/O, reads no blob bytes, and writes no text bytes into any event.

Design source: [docs/posting/reading.md](../../../../docs/posting/reading.md).

## Actions (tool family `inbox`, declared at `{8, 1}`)

| Tool | Name | Allowed roles | Args |
|---:|---|---|---|
| 0 | `inbox_waiting` | Owner, granted responder (filtered) | `offset?` |
| 1 | `inbox_get` | Owner, granted responder (if granted) | `thread_id`, `offset?` |
| 2 | `inbox_seen` | Owner, granted responder (if granted) | `thread_id`, `message_id?` |
| 3 | `inbox_dismiss` | Owner, granted responder (if granted) | `thread_id`, `message_id?` |
| 4 | `inbox_reply_draft` | Owner, granted responder (if granted) | `thread_id`, `nonce`, `text_blob` |
| 5 | `inbox_reply_draft_model` | Owner, granted responder (if granted) | `thread_id`, `nonce`, `text_blob` |
| 6 | `inbox_reply_rewrite` | Owner only | `reply_id`, `text_blob` |
| 7 | `inbox_reply_approve` | Owner only | `reply_id`, `expected_hash`, `revision` |
| 8 | `inbox_reply_withdraw` | Owner only | `reply_id` |
| 9 | `inbox_reply_resolve` | Owner only | `reply_id`, `resolution`, `far_id_hash?` |
| 10 | `inbox_audit` | Owner only | `show?`, `person?`, `thread_id?`, `audit_action?`, `from_day?`, `to_day?`, `offset?` |

Every call writes exactly one `mail.inbox_viewed` audit entry and one `mail.inbox_answered` entry in the same step.

## Access rules and zero existence oracle

- Service classes (`2`, `3`), `person = 0`, unknown persons, and removed persons are refused before JSON parsing with
  `Refused: caller not permitted.\n` (audit `2 refused`).
- Active staff without any live grant receive `Not found: no such thread.\n` on every action before JSON parsing
  (audit `2 refused`).
- Granted responders are refused on tools `6..10` before JSON parsing with an owner-only sentence (audit `2 refused`).
- Missing, expired (all messages `removed`), erased (`mail.thread_erased`), and unpermitted threads return the exact
  byte-identical answer `Not found: no such thread.\n`.
- `inbox_reply_draft_model` emits `mail.reply_draft` with `author_kind = 2` and `person = 0` (setting `disclosure = 1`)
  while `mail.inbox_viewed` records the calling person's id.
- Inline `"text"` is rejected without echoing any value.

## Refused approval reason sentences (`mail.replies` codes 1..17)

| Code | Name | Sentence |
|---:|---|---|
| 1 | `FULL` | `The replies table has 256 open replies and cannot accept another draft.` |
| 2 | `NOT_FOUND` | `The reply id does not exist in the replies state.` |
| 3 | `THREAD_UNKNOWN` | `The thread id has no recorded inbound message and recipient mark.` |
| 4 | `BAD_INPUT` | `The request carries an invalid field value or non-zero reserved bytes.` |
| 5 | `BAD_HASH` | `The hash field is all zeroes or malformed.` |
| 6 | `BAD_CHANNEL` | `The channel number is outside 1 to 16.` |
| 7 | `BAD_AUTHOR` | `The author kind must be person or model.` |
| 8 | `PERSON_REQUIRED` | `A person identifier greater than zero is required for this action.` |
| 9 | `BAD_TRANSITION` | `The reply cannot make that state transition from its current state.` |
| 10 | `HASH_MISMATCH` | `The approved hash or revision does not match the current draft.` |
| 11 | `SAME_HASH` | `A person rewrite must change the text hash; disclosure stays set on model drafts.` |
| 12 | `WINDOW_CLOSED` | `The channel answer window for this thread has already closed (closed at <utc> UTC).` |
| 13 | `IN_FLIGHT` | `Another reply for this thread is already ready and in flight.` |
| 14 | `UNKNOWN_LOCKED` | `A reply with unknown outcome cannot be made ready until a person resolves it.` |
| 15 | `BAD_WINDOW` | `The answer window exceeds the allowed maximum of 31536000 seconds.` |
| 16 | `DUPLICATE` | `A reply with this thread and nonce already exists.` |
| 17 | `RECORD_WINDOW_CLOSED` | `The far-side answer window for this record has already closed (closed at <utc> UTC).` |

## Tests

- `tests/inbox_ask_access_test.c`: every role, zero oracle, one audit entry per call, mark batch/single, unknown tool.
- `tests/inbox_ask_replies_test.c`: draft/model draft/rewrite/approve/withdraw/resolve, approval refusals, inline text.
- `tests/inbox_ask_refusal_test.c`: ticket, address, authorization, argument, blob, offset, and thread refusals.
- `tests/inbox_ask_read_refusal_test.c`: mark single refusals and audit argument refusals.
- `tests/inbox_ask_reply_refusal_test.c`: draft, rewrite, and approve refusals, including capacity and windows.
- `tests/inbox_ask_resolve_refusal_test.c`: approve invariant probes, withdraw and resolve refusals, reply argument refusals.
- `tests/inbox_ask_fuzz.c`: arbitrary JSON arguments and extreme caller/tool values over seeded threads.
