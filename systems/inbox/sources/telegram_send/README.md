# sources.telegram_send

Pure outbound Telegram Bot API reply sender, `outcall.request_blobs` codec, and answer parser in
`systems/inbox/sources`. It holds no writable static data, performs no I/O, reads no clock, and never reads reply text
or chat id blob bytes.

Design source: [docs/posting/reading.md](../../../../docs/posting/reading.md).

## Request format

- Service `SOURCES_SERVICE_TELEGRAM_SEND` (3), operation `SOURCES_OP_SEND_MESSAGE` (4).
- Method `POST`, host `api.telegram.org`, content type `application/json`, `to_blob = 1`.
- Setting `to_blob = 1` keeps all far-side answer bodies (including error descriptions) in swept blobs instead of
  storing them inline in the event log.
- Path template (via `lib/fmt/cred`): `"/bot" + CRED_SECRET("TELEGRAM_BOT_TOKEN") + "/sendMessage"`.
- Body: three independent `cred` literal chunks spliced around two `OUTCALL_BLOB_ENC_JSON_STRING` blobs:
  blob `0` is the canonical decimal `chat_id` blob (`1..20` B), blob `1` is the approved reply text blob (`1..8192` B).
- Sent as plain text with no `parse_mode`.

## Retry and outcome rules

- At most one call in flight on service `3` (queue holds up to `16` items).
- `HTTP 200` with `ok:true` and `result.message_id > 0` emits `sources.send_ended` with outcome `sent` (1) and
  `far_id_hash = SHA-256("tg:sent:<message_id>")`.
- `HTTP 429` with positive `retry_after` (header or JSON `parameters.retry_after`, clamped `1..3600` s) retries up to
  `3` total attempts. `429` without `retry_after` ends `failed` (`REFUSED`) with no retry.
- `401`/`403` and `HTTPS_NO_SECRET` end `failed` (`BAD_CONFIG`). `400`/`404`/`406`/`413`/`415`/`422` end `failed`
  (`REFUSED`). No far-side description text is stored in any event.
- `HTTPS_BAD_BLOB`, `HTTPS_BUSY`, pre-send `UNREACHABLE`/`TLS`/`TIMEOUT` (`exchanged = 0`), and cancels before
  `outcall.go` end `failed` (`NOT_SENT` or `UNREACHABLE`).
- An invalid Telegram `send_wanted` (zero or oversized blob length, zero sequence, id or hash) ends `failed`
  (`NOT_SENT`), or `failed` (`TOO_LONG`) when `text_bytes` is above `8192`, before any call. Wrong-channel or
  duplicate wants are ignored.
- An `outcall.go` on another service or operation is ignored. A go whose call, sequence, reply id or reserved argument
  does not match a wanted send is refused with an `outcall.result` (`REFUSED`, `NOT_SENT`) and leaves it waiting.
- `5xx`, whatever code its body names, malformed JSON, `BAD_ANSWER`, `TOO_LARGE`, `NO_ROOM`, `LOST`, `AGAIN`,
  exchanged `TIMEOUT`/`UNREACHABLE`, and `rt.started` end `unknown` and are never retried.

## Tests

- `telegram_send_test`: request shape, sent id, refusals, retry schedule, cancel, restart, and queue cap.
- `telegram_send_audit_request_test`: blob size bounds, wanted refusals, queue cap, and go matching refusals.
- `telegram_send_audit_answer_test`: 200 ok, ok false, and far-side description absence.
- `telegram_send_audit_retry_test`: 429 retry bounds, third attempt, listed 4xx, and 5xx outcomes.
- `telegram_send_audit_driver_test`: every driver outcome before and after exchange, and an unknown outcome.
- `telegram_send_audit_json_test`: malformed JSON structure, duplicate keys, and nesting.
- `telegram_send_audit_json_number_test`: malformed numeric fields and their bounds.
- `telegram_send_audit_body_test`: missing blob, empty blob, layout rejection, stale answers, and status clamp.
- `telegram_send_audit_flow_test`: wanted drops, cancel positions, outcall want folds, tick, and restart.
- `telegram_send_audit_done_test`: done refusals, ignored services and calls, lost, unknown, and retry wake.
- `telegram_send_parse_fuzz`: answer, request, queue, stored answer, done, started, tick, and raw stored events.
