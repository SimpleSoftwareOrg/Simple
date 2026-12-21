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
- `5xx`, malformed JSON, `BAD_ANSWER`, `TOO_LARGE`, `NO_ROOM`, `LOST`, `AGAIN`, exchanged `TIMEOUT`/`UNREACHABLE`,
  and `rt.started` end `unknown` and are never retried.
