# sources.telegram_in

Pure inbound polling, request-building, and answer-parsing module for the Telegram Bot API in `systems/inbox/sources`.
It holds no writable static data, performs no I/O, reads no clock, and calls no other module.
All message text is treated strictly as untrusted data: no text byte selects a tool, recipient, or address, and no
text byte, bot token, or raw Telegram chat/user id is written into any emitted event.

Design sources: [docs/posting/reading.md](../../../../docs/posting/reading.md) and
[inbox.sources catalog](../catalog/README.md).

## Request format

- Method: `POST`, host: `api.telegram.org`, content type: `application/json`, `to_blob = 1`.
- Path template (via `lib/fmt/cred`): `"/bot" + CRED_SECRET("TELEGRAM_BOT_TOKEN") + "/getUpdates"`.
  The bot token is named as a secret and never stored in any event or state slot.
- JSON body (wrapped as one `cred` literal template so `lib/drv/https` fills it cleanly):
  `{"offset":<N>,"limit":<L>,"timeout":<T>,"allowed_updates":["message","channel_post"]}`.

## Polling and offset rules

- One call in flight at a time.
- Defaults: `period_s = 60` (`10..86400`), `timeout_s = 0` (`0..60`), `limit = 20` (`1..64`, capped by `EV_MAX_MOST = 64`).
- `next_offset` is selector state, advanced only by `sources.offset_advanced` emitted **after** every accepted message
  in the answer has been emitted as `sources.message_ready` + `sources.text_span`.
- On a restart between `outcall.answered` and `sources.offset_advanced`, replaying the answer emits the same
  deterministic `sources.message_ready` hashes (deduplicated by `mail.messages` on `message_id`) and advances the offset.
- Updates with `update_id < next_offset`, unsupported update kinds, chats off the allow list, or messages without
  non-empty `text`/`caption` are counted and dropped without copying any text byte into any event; they still advance
  the offset so Telegram does not redeliver them.
- `409` (conflict) and `401` (unauthorized) emit `sources.stopped` once (reasons `1` and `2`) and halt polling.
- `429` (rate limited) returns `OUTCALL_OUTCOME_LIMITED` with `retry_after_s` (`1..3600`) and waits before retrying.
- Malformed responses return `OUTCALL_OUTCOME_BAD_ANSWER` without emitting any message record or advancing the offset.

## Blob storage limitation and span output

The existing `outcall` + HTTPS driver chain stores an entire HTTP answer as one blob (`to_blob = 1`), not one blob per
message text. This module therefore emits `sources.text_span` for each accepted message alongside `sources.message_ready`:
- `blob_hash`: SHA-256 of the answer blob when `in_blob = 1` (zero when inline `in_blob = 0`).
- `offset`, `raw_bytes`: byte range of the quoted JSON string inside the answer body/blob.
- `text_hash`, `text_bytes`: SHA-256 and byte length of the decoded UTF-8 text (matching `sources.message_ready`).

A later driver task is needed to slice and store each decoded message text as its own removable blob by `text_hash`.

## Recipient blob reference

For each accepted message, `telegram_in` also emits `sources.recipient_blob` (104 B) containing `thread_key_hash`,
`recipient_mark_hash`, `blob_hash = SHA-256(<canonical decimal chat_id>)`, `blob_bytes` (1..20), and `channel = 1`.
No raw chat id byte enters any event; the local buffer used to hash the decimal string is wiped immediately.
Because pure modules cannot write blobs and `io.blob_part` payloads enter the raw event file, the application's ingest
edge must store the canonical decimal `chat_id` blob in the blob store under that SHA-256 before a reply can be sent.

## Identity and hashing

All identifiers are SHA-256 digests over domain-separated canonical decimal strings:
- Allow-list / chat hash: `SHA-256("tg:chat:<chat_id>")` (only hashes are stored in events).
- External message id hash: `SHA-256("tg:msg:<chat_id>:<message_id>")`.
- Thread key hash: `SHA-256("tg:thread:<chat_id>:<message_thread_id>")` when present, else
  `SHA-256("tg:reply:<chat_id>:<reply_to_message.message_id>")` when replying, else chat hash.
- Sender hash: `SHA-256("tg:from:<from_id>")` when `from.id` is present, else `SHA-256("tg:channel:<chat_id>")`.
- `text` takes precedence over `caption` when both are present.

## Measured stored bytes per idle poll

Measured by `telegram_in_poll/idle_poll_stored_bytes_measured` using `EV_RECORD_EVENT_OVERHEAD = 48` bytes per event
plus payload rounded up to 8 bytes (for `{"ok":true,"result":[]}`):
- Module output on poll start (`poll_started` + `outcall.want` + `clock.wake`): `240` B.
- Module output on `outcall.go` (`outcall.request`): `280` B.
- Module output on idle `outcall.answered` (`poll_ended` + `outcall.result`, no `offset_advanced`): `200` B.
- Module output on `outcall.done` (`clock.wake`): `56` B.
- Module-emitted total: `776` B per idle poll (`1,117,440` B/day at default `period_s = 60`, 1,440 polls/day).
- Including external inputs (`clock.tick` 64 B, `outcall.go` 144 B, `outcall.answered` 176 B, `outcall.done` 120 B = 504 B):
  `1,280` B per idle poll (`1,843,200` B/day at 1,440 polls/day).

## Selectors

- `telegram_in_offset` — current `next_offset` (`0` initially).
- `telegram_in_allow_count` — number of allowed chat hashes (`0..64`).
- `telegram_in_chat_allowed` — whether a chat hash is on the allow list.
- `telegram_in_last_counts` — `updates`, `accepted`, `dropped`, and `no_text` of the last poll.
- `telegram_in_stopped` — whether polling is stopped and why (`1` conflict, `2` credential refused).
- `telegram_in_in_flight` — whether one call is currently in flight.
- `telegram_in_poll_settings` — effective `period_s`, `timeout_s`, `limit`, and `channel`.

## Service checks

- `getUpdates` accepts JSON `POST` bodies with `offset`, `limit`, `timeout`, and `allowed_updates`.
- `api.telegram.org` accepts `limit` up to `64` (Telegram allows `1..100`; Simple caps `EV_MAX_MOST = 64`).
- `OUTCALL_BUDGET_MAX_MS = 15000` bounds any single HTTP request; non-zero long-poll `timeout_s` above 14 s needs a
  larger driver budget before live use.
- Error responses for `401`, `409`, and `429` carry `{"ok":false,"error_code":N,...}` and `parameters.retry_after`
  for `429`.
- `update_id` values are non-negative signed 64-bit integers and strictly below `INT64_MAX`.
- Decoded message text/caption fits within `TELEGRAM_IN_TEXT_SCRATCH = 16384` bytes (4,096 UTF-8 chars * 4 B max).
- `sources.message_ready` is routed to `mail.receive_message` in the future `systems/inbox` composition root.

## Tests

- `tests/telegram_in_poll_test.c` pins defaults, request shape, allow list, idle bytes, and replay.
- `tests/telegram_in_parse_test.c` pins accepted updates, allow-list drops, threading, and text spans.
- `tests/telegram_in_error_test.c` pins stop reasons, limited retries, malformed shapes, driver timeout, and settings.
- `tests/telegram_in_privacy_test.c` pins that no token or message text reaches any emitted event.
- `tests/telegram_in_refusal_envelope_test.c` pins envelope, root, error_code, and parameters refusals.
- `tests/telegram_in_refusal_update_test.c` pins result array and update_id refusals, including the 64-update limit.
- `tests/telegram_in_refusal_answer_test.c` pins answer body, handler, status, error_code, and driver outcome refusals.
- `tests/telegram_in_refusal_message_test.c` pins message, chat, from, and reply shape refusals.
- `tests/telegram_in_refusal_fields_test.c` pins scalar and text refusals plus overlong text and missing field behaviour.
- `tests/telegram_in_refusal_settings_test.c` pins settings, enabled, chat, stopped, done, and offset refusals.
- `tests/telegram_in_refusal_argument_test.c` pins outcall_go argument refusals and the accepted limits.
- `tests/telegram_in_parse_fuzz.c` is the fuzz target for arbitrary answer bodies.
