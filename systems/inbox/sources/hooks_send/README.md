# sources.hooks_send

Pure outbound Page comment reply sender, `outcall.request_blobs` codec, and answer parser in
`systems/inbox/sources`. It holds no writable static data, performs no I/O, reads no clock, and never reads the comment
id or reply text blob bytes. The approved reply is public under the Page's name.
Design source: [docs/posting/reading.md](../../../../docs/posting/reading.md).

## Assumed request format

The repository states no Page comment reply call; this form is **assumed** from the Graph API shape:

- Service `SOURCES_SERVICE_PAGE_SEND` (5), operation `SOURCES_OP_REPLY_COMMENT` (6).
- Method `POST`, host `graph.facebook.com`, version `v21.0`, content type
  `application/x-www-form-urlencoded`, `to_blob = 1`.
- Path template: `/v21.0/<comment id>/comments`. The comment id is blob `0` as one
  `OUTCALL_BLOB_ENC_PATH_SEGMENT` between the `/v21.0/` prefix and the `/comments` suffix (`1..128` bytes of
  letters, digits, `-`, `.`, `_`, `~`, not `.` or `..`).
- Authorization template (same name as the posting Facebook codec):
  `GROUP(LITERAL "Bearer ", SECRET "FACEBOOK_PAGE_TOKEN")`. No token byte is stored in any event or state.
- Body: `message=<approved reply text>`; blob `1` is the reply text blob as `OUTCALL_BLOB_ENC_URLENCODED`
  (`1..8192` bytes).
- `hooks_in` emits `sources.recipient_blob_long` for a lawful Page comment id with `thread_key_hash`,
  `recipient_mark_hash`, `blob_hash = SHA-256(comment id)`, `blob_bytes`, and `channel = 4`. The application ingest edge
  stores the decoded comment id bytes in `lib/drv/blobs` under that hash. A comment with an unlawful id gets no recipient
  blob: the thread stays readable, and a reply to it ends `failed` before any call.

## Retry and outcome rules

- At most one call in flight on service `5` (queue holds up to `16` items).
- Success answer: `HTTP 200` with a JSON object holding a string `"id"` and no `"error"` field. It emits
  `sources.send_ended` with outcome `sent` (1) and `far_id_hash = SHA-256("fb:sent:" || reply id)`.
- Error answer: `{"error":{"code":N,...}}`; only the numeric code is read, never any text.
- `401`, `403`, error codes `10`, `190`, `200` to `299`, and `HTTPS_NO_SECRET` end `failed` with the authorization
  class (`BAD_CONFIG`, 3) and are not retried.
- `429` and Graph rate codes `4`, `17`, `32`, `613` with positive `Retry-After` or `retry_after_s` (clamped
  `1..3600` s) retry up to `3` total attempts; without a wait they end `failed` (`REFUSED`, 1).
- Other `4xx`, `413`, error codes `100` and `368` end `failed` (`REFUSED`, 1). `5xx`, malformed JSON, a `200`
  without a lawful `"id"`, `BAD_ANSWER`, `TOO_LARGE`, `NO_ROOM`, `LOST`, `AGAIN`, exchanged
  `TIMEOUT`/`UNREACHABLE`, and `rt.started` end `unknown` and are never retried.
- `HTTPS_BAD_BLOB`, `HTTPS_BUSY`, pre-send `UNREACHABLE`/`TLS`/`TIMEOUT` (`exchanged = 0`), and cancels before
  `outcall.go` end `failed` (`NOT_SENT` 4 or `UNREACHABLE` 2).
- A timeout or a restart in flight ends `unknown`, never sent twice without a person.

## Limits

| Limit | Value |
|---|---:|
| Queue | 16 |
| Retry attempts | 3 |
| Reply text | `1..8192` bytes |
| Comment id blob | `1..128` bytes |
| Retry wait | `1..3600` s |

## Selectors and tests

- `sources.hooks_send` holds the queue, counters, wake time, and retry state.
- `tests/hooks_send_test.c` pins the request, path, auth, body, outcomes, retries, restart, cancel, and limits.
- `tests/hooks_send_parse_fuzz.c` is the answer parser fuzz target.
