# sources.reviews_send

Pure outbound business-profile review reply sender, `outcall.request_blobs` codec, and answer parser in
`systems/inbox/sources`. It holds no writable static data, performs no I/O, reads no clock, and never reads the
review id or reply text blob bytes. The approved reply text becomes public under the business's name.
Design source: [docs/posting/reading.md](../../../../docs/posting/reading.md).
Reference method: `accounts.locations.reviews.updateReply`.

## Request format

- Service `SOURCES_SERVICE_REVIEWS_SEND` (4), operation `SOURCES_OP_REPLY_REVIEW` (5).
- Method `PUT`, host `mybusiness.googleapis.com`, content type `application/json`, `to_blob = 1`.
- Path template: `/v4/accounts/<account>/locations/<location>/reviews/<review id>/reply`.
  The two numbers are the digits `reviews_in` keeps from `sources.reviews_target`; without them the reply ends `failed`
  (`BAD_CONFIG`) before any call. `<review id>` is blob `0` as one
  `OUTCALL_BLOB_ENC_PATH_SEGMENT` inserted between the `/reviews/` prefix and the `/reply` suffix.
- Authorization template (same credential name as `reviews_in`): `GROUP(LITERAL "Bearer ", TAKEN "access_token")`.
  No token byte is stored in any event or state.
- Token request: operation `SOURCES_OP_REFRESH_TOKEN` (3) on service `4`, built by `reviews_shared` like that of
  `reviews_in`. Both modules fill one slot of the driver, so either may use the token the other has fetched.
- Body: one JSON object with one field, `{"comment":"<approved reply text>"}`. Body template chunks are
  `{"comment":"` and `"}`; blob `1` is the approved reply text blob as `OUTCALL_BLOB_ENC_JSON_STRING`.
  Blob `0` is the review id blob (`1..128` B, a lawful path segment); blob `1` is the reply text blob (`1..4096` B).
- `reviews_in` stores `SHA-256(review id)` and the review id length in `sources.recipient_blob_long`; the
  application ingest edge stores the decoded review id bytes in the blob store under that hash. A review whose name
  does not start with the configured account and location, or whose id is not a lawful segment, gets no recipient
  blob: the thread stays readable, and a reply to it ends `failed` before any call.
- A reply text longer than `4096` bytes is not sent: the reply ends `failed` with `SOURCES_SEND_FAIL_TOO_LONG` (5)
  before any call.
- One reply exists per review; a later reply replaces the earlier one at the far side.

## Retry and outcome rules

- At most one call in flight on service `4` (queue holds up to `16` items).
- Success answer: `HTTP 200` with a JSON object holding a string `"comment"` and no `"error"` field. It emits
  `sources.send_ended` with outcome `sent` (1) and `far_id_hash` equal to the stored `SHA-256(review id)`.
- Error answer: `{"error":{"code":N,...}}`; only the numeric code is read, never any text.
- `HTTP 429` with positive `Retry-After` (clamped `1..3600` s) retries up to `3` total attempts. `429` without a wait
  ends `failed` (`REFUSED`) with no retry.
- `401` and `HTTPS_NO_SECRET` ask for one token, and the reply goes out once more with it: neither had been taken by the
  far side. A second `401` or `HTTPS_NO_SECRET`, or a refused token request, ends `failed` (`BAD_CONFIG`). A token
  request without an answer ends `failed` (`UNREACHABLE` or `NOT_SENT`), never `unknown`, and is not retried.
  A reply cancelled during the token request ends `failed` (`NOT_SENT`) and is not sent.
- `403` ends `failed` (`BAD_CONFIG`) with the authorization class and is not retried. `404` (the review is gone) and every other unexpected status end `failed` (`REFUSED`).
- `HTTPS_BAD_BLOB`, `HTTPS_BUSY`, pre-send `UNREACHABLE`/`TLS`/`TIMEOUT` (`exchanged = 0`), and cancels before
  `outcall.go` end `failed` (`NOT_SENT` or `UNREACHABLE`).
- An `outcall.go` on another service or operation is ignored. A go whose call, sequence, reply id or reserved argument
  does not match a wanted send is refused with an `outcall.result` (`REFUSED`, `NOT_SENT`) and leaves it waiting.
- `5xx`, whatever code its body names, malformed JSON, a 200 without `"comment"`, `BAD_ANSWER`, `TOO_LARGE`,
  `NO_ROOM`, `LOST`, `AGAIN`, exchanged `TIMEOUT`/`UNREACHABLE`, and `rt.started` end `unknown` and are never retried.
- A timeout or a restart in flight ends `unknown`, never sent twice without a person.

## Tests

- `tests/reviews_send_test.c` — request shape, success and error outcomes, retries, restart, cancel, and limits.
- `tests/reviews_send_token_test.c` — the token request, the reply after it, refusals, cancel, and missing numbers.
- `tests/reviews_send_refusal_json_test.c` — malformed answer JSON, nesting depth, and code parsing refusals.
- `tests/reviews_send_refusal_answer_test.c` — answer body bounds and driver outcome mapping refusals.
- `tests/reviews_send_refusal_http_test.c` — HTTP status and error-code classification refusals.
- `tests/reviews_send_refusal_wanted_test.c` — send wanted field refusals and ignored duplicate or wrong-channel inputs.
- `tests/reviews_send_refusal_request_test.c` — cancel states, outcall go argument refusals, and request budget clamping.
- `tests/reviews_send_refusal_done_test.c` — outcall done outcome classification, bounds clamping, and retry waits.
- `tests/reviews_send_parse_fuzz.c` — fuzz target for arbitrary answer bodies and driver outcomes.
