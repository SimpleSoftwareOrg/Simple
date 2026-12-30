# sources.hooks_send

Pure outbound Page and Instagram comment and direct message reply sender, `outcall.request_blobs` codec, and answer
parser in `systems/inbox/sources`. It holds no writable static data, performs no I/O, reads no clock, and never reads
the comment id, recipient id, or reply text blob bytes.
A comment reply is public under the account's name. A direct message reply goes privately to the person who wrote it,
inside the answer window recorded for the thread.
Design source: [docs/posting/reading.md](../../../../docs/posting/reading.md).

## Assumed request format

The repository states no Page comment reply call and no Page direct message call; both forms are **assumed** from the
Graph API shape.
The Graph API version `v26.0` was chosen on 2026-12-22. Check it against the version table of the Graph API again each year.

Page comment reply (existing form):

- Service `SOURCES_SERVICE_PAGE_SEND` (5), operation `SOURCES_OP_REPLY_COMMENT` (6).
- Method `POST`, host `graph.facebook.com`, version `v26.0`, content type
  `application/x-www-form-urlencoded`, `to_blob = 1`.
- Path template: `/v26.0/<comment id>/comments`. The comment id is blob `0` as one
  `OUTCALL_BLOB_ENC_PATH_SEGMENT` between the `/v26.0/` prefix and the `/comments` suffix (`1..128` bytes of
  letters, digits, `-`, `.`, `_`, `~`, not `.` or `..`).
- Authorization template (same name as the posting Facebook codec):
  `GROUP(LITERAL "Bearer ", SECRET "FACEBOOK_PAGE_TOKEN")`. No token byte is stored in any event or state.
- Body: `message=<approved reply text>`; blob `1` is the reply text blob as `OUTCALL_BLOB_ENC_URLENCODED`
  (`1..8192` bytes).

Page direct message reply (assumed Graph Send API form):

- Service `SOURCES_SERVICE_PAGE_SEND` (5), operation `SOURCES_OP_REPLY_MESSAGE` (7).
- Method `POST`, host `graph.facebook.com`, version `v26.0`, content type
  `application/x-www-form-urlencoded`, `to_blob = 1`.
- Path template: `/v26.0/me/messages` (Page token identifies the Page; no Page id is stored raw).
- Authorization template: the same `Bearer FACEBOOK_PAGE_TOKEN` template.
- Body form fields: `recipient=%7B%22id%22%3A%22<blob 0>%22%7D&messaging_type=RESPONSE&message=<blob 1>`.
  Blob `0` is the far-side sender id from `hooks_in` as `OUTCALL_BLOB_ENC_URLENCODED` (`1..128` letter, digit,
  `-`, `.`, `_`, `~` bytes); blob `1` is the approved reply text as `OUTCALL_BLOB_ENC_URLENCODED` (`1..8192` bytes).
- The `messaging_type=RESPONSE` field marks the call as a response to the person's message, inside the answer window.

Instagram comment reply (ASSUMED from the Instagram Graph API shape):

- Service `SOURCES_SERVICE_INSTAGRAM_SEND` (6), operation `SOURCES_OP_REPLY_INSTAGRAM_COMMENT` (8).
- Method `POST`, host `graph.facebook.com`, version `v26.0`, content type
  `application/x-www-form-urlencoded`, `to_blob = 1`.
- Path template: `/v26.0/<comment id>/replies`. The comment id is blob `0` as one
  `OUTCALL_BLOB_ENC_PATH_SEGMENT` between the `/v26.0/` prefix and the `/replies` suffix (`1..128` bytes of
  letters, digits, `-`, `.`, `_`, `~`, not `.` or `..`).
- Authorization template (same secret name as the posting Instagram codec):
  `GROUP(LITERAL "Bearer ", SECRET "IG_ACCESS_TOKEN")`. No token byte is stored in any event or state.
- Body: `message=<approved reply text>`; blob `1` is the reply text blob as `OUTCALL_BLOB_ENC_URLENCODED`
  (`1..8192` bytes).

Instagram direct message reply (ASSUMED from the Graph Send API shape, with the Instagram credential):

- Service `SOURCES_SERVICE_INSTAGRAM_SEND` (6), operation `SOURCES_OP_REPLY_INSTAGRAM_MESSAGE` (9).
- Method `POST`, host `graph.facebook.com`, version `v26.0`, content type
  `application/x-www-form-urlencoded`, `to_blob = 1`.
- Path template: `/v26.0/me/messages` (the Instagram token identifies the account; no account id is stored raw).
- Authorization template: the same `Bearer IG_ACCESS_TOKEN` template.
- Body form fields: `recipient=%7B%22id%22%3A%22<blob 0>%22%7D&messaging_type=RESPONSE&message=<blob 1>`.
  Blob `0` is the far-side sender id from `hooks_in` as `OUTCALL_BLOB_ENC_URLENCODED` (`1..128` letter, digit,
  `-`, `.`, `_`, `~` bytes); blob `1` is the approved reply text as `OUTCALL_BLOB_ENC_URLENCODED` (`1..8192` bytes).
- The `messaging_type=RESPONSE` field marks the call as a response to the person's message, inside the answer window.

`hooks_in` emits `sources.recipient_blob_long` for a lawful comment id with `thread_key_hash`,
`recipient_mark_hash`, `blob_hash = SHA-256(id)`, `blob_bytes`, and channel `4` (Page) or `6` (Instagram). It emits
the same entry for a lawful direct message sender id with `blob_hash = SHA-256(sender id)`, `blob_bytes`, and
channel `3` (Page) or `5` (Instagram). The application ingest edge stores the decoded id bytes in `lib/drv/blobs`
under that hash. A comment or message with an unlawful id gets no recipient blob: the thread stays readable, and a
reply to it ends `failed` before any call.

## Retry and outcome rules

- At most one call in flight on service `5` (Page) and one on service `6` (Instagram); each queue holds up to
  `16` items.
- Success comment answer (Page or Instagram): `HTTP 200` with a JSON object holding a string `"id"` and no
  `"error"` field. It emits `sources.send_ended` with outcome `sent` (1) and
  `far_id_hash = SHA-256("fb:sent:" || reply id)`.
- Success message answer (Page or Instagram): `HTTP 200` with a JSON object holding a string `"message_id"` and no
  `"error"` field. It emits `sources.send_ended` with outcome `sent` (1) and
  `far_id_hash = SHA-256("fb:sent:" || message id)`. `"recipient_id"` is ignored and never stored. A message
  answer with only `"id"` ends `unknown`.
- Error answer: `{"error":{"code":N,...}}`; only the numeric code is read, never any text.
- `401`, `403`, error codes `10`, `190`, `200` to `299`, and `HTTPS_NO_SECRET` end `failed` with the authorization
  class (`BAD_CONFIG`, 3) and are not retried.
- `429` and Graph rate codes `4`, `17`, `32`, `613` with positive `Retry-After` or `retry_after_s` (clamped
  `1..3600` s) retry up to `3` total attempts; without a wait they end `failed` (`REFUSED`, 1).
- Other `4xx`, `413`, error codes `100` and `368` end `failed` (`REFUSED`, 1). `5xx`, whatever code its body
  names, malformed JSON, a `200` without a lawful id field, `BAD_ANSWER`, `TOO_LARGE`, `NO_ROOM`, `LOST`, `AGAIN`,
  exchanged `TIMEOUT`/`UNREACHABLE`, and `rt.started` end `unknown` and are never retried.
- `HTTPS_BAD_BLOB`, `HTTPS_BUSY`, pre-send `UNREACHABLE`/`TLS`/`TIMEOUT` (`exchanged = 0`), and cancels before
  `outcall.go` end `failed` (`NOT_SENT` 4 or `UNREACHABLE` 2).
- An `outcall.want` whose call is zero, or whose sequence, reply id or reserved argument does not match a queued item,
  is ignored.
- An `outcall.go` on another service or operation is ignored. A go whose call, sequence, reply id or reserved argument
  does not match a wanted send, or whose answer window is closed, is refused with an `outcall.result` (`REFUSED`,
  `NOT_SENT`) and leaves the send wanted.
- A timeout or a restart in flight ends `unknown`, never sent twice without a person.

## Answer window at send time

- Each Page or Instagram message send carries the thread's effective `window_closes_utc` from `mail.replies`
  (`0` means no limit).
- At `outcall.go` the sender checks the host event time against that close time. At the window's last second the call
  is built; at or after the close time the call is refused before any request blob is emitted and ends `failed`.
- The actor also checks the same close time against its own host event clock when handling `mail.reply_ready` and
  classifies the failed send as `window closed` (reply fail reason `6`), shown as `status=window closed` in `waiting`.
- The reply's message stays open after that failure, so a person still sees the thread in `waiting`.

## Limits

| Limit | Value |
|---|---:|
| Queue | 16 |
| Retry attempts | 3 |
| Reply text | `1..8192` bytes |
| Comment id or Page message sender id blob | `1..128` bytes |
| Retry wait | `1..3600` s |

## Selectors and tests

- `sources.hooks_send` holds the queue, counters, wake time, and retry state.
- `tests/hooks_send_test.c` pins the Page comment request, path, auth, body, outcomes, retries, restart, cancel, and limits.
- `tests/hooks_send_page_test.c` pins the Page message request, path, auth, body, answer form, and window close check.
- `tests/hooks_send_instagram_test.c` pins the Instagram comment and message requests, auth template, answer forms,
  unauthorized refusal, and window close check.
- `tests/hooks_send_refusal_test.c` pins the wanted and page send input refusals.
- `tests/hooks_send_cancel_refusal_test.c` pins the cancel and public helper input refusals.
- `tests/hooks_send_event_refusal_test.c` pins the outcall want and go event refusals.
- `tests/hooks_send_done_refusal_test.c` pins the outcall done and answer sequence refusals.
- `tests/hooks_send_answer_refusal_test.c` pins the HTTP answer refusals.
- `tests/hooks_send_driver_refusal_test.c` pins the driver outcome and answer body refusals.
- `tests/hooks_send_json_refusal_test.c` pins the answer JSON parser refusals for comment forms.
- `tests/hooks_send_message_json_refusal_test.c` pins the answer JSON parser refusals for message forms.
- `tests/hooks_send_parse_fuzz.c` is the answer parser fuzz target for all four reply forms.
