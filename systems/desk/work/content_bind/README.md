# content_bind

`systems/desk/work/content_bind` is a pure work module that fetches, verifies, parses, and binds approved job content
before a playbook run begins. It runs on `outcall.queue` as service `2`, operation `1` (`desk_blob`).

## Wire request

For each claimed blob (text blob at slot `0`, images at slots `1..4`), `content_bind` sends `POST <path>` (default
`/mcp`) with JSON-RPC 2.0 `tools/call`, tool `"posting"`, the three literal headers `MCP-Protocol-Version:
2026-07-28`, `Mcp-Method: tools/call`, and `Mcp-Name: posting`, the bearer authorization template, and `arguments`:

- `action`: `"desk_blob"`
- `job_id`: 32 lowercase hex characters
- `lease_seq`: unsigned integer
- `hash`: 64 lowercase hex characters

The request uses `outcall.request_headers` with `to_blob = 1`, so the HTTPS driver places the reply body in the blob store and reports its hash.

## Reply envelope

The reply body is a JSON-RPC 2.0 JSON object in the blob store:

`{"jsonrpc":"2.0","id":9,"result":{"content":[{"type":"text","text":"..."}],"isError":false}}`

- `jsonrpc` must be `"2.0"` and `result` must be an object with a `content` array.
- The first `content` item must be an object with `type` `"text"` and a string `text`.
- `id` may be any scalar; `isError` is an optional boolean; unknown extra keys and later content items are ignored.
- Duplicate recognized keys, malformed JSON or escapes, invalid UTF-16 surrogate pairs, `result` together with
  `error`, a JSON-RPC `error` object, a non-object `result`, missing fields, or a non-`"text"` first item fail with
  `"blob fetch failed"`.

Refusal answers set `isError: true` and put one code in `text`:

| `text` code | Fail code | Reason |
|---|---|---|
| `not_found` | `WORK_FAIL_BLOB_MISSING` (1) | `"blob missing"` |
| `lease_lost` | `WORK_FAIL_LEASE_LOST` (9) | `"lease lost"` |
| `bad_content` | `WORK_FAIL_BAD_CONTENT` (7) | `"bad content"` |
| any other code | `WORK_FAIL_BLOB_FETCH` (5) | `"blob fetch failed"` |

`not_allowed`, `job_unknown`, `invalid_argument`, `unavailable`, and unknown codes all map to `"blob fetch failed"`.

The `text` value is decoded as a JSON string (escapes and UTF-16 surrogate pairs included). The decoded bytes must
match the expected length and SHA-256 hash from the claim: length mismatch is `"blob length mismatch"`, hash mismatch is
`"blob hash mismatch"`. Reply blob bytes that do not hash to the answered blob hash fail `"blob hash mismatch"`.
Malformed envelope or decoded-string failures are `"blob fetch failed"`.

## Checks and failure reasons

- Precheck rejects missing hash or length, `has_text_blob == 0 && image_count == 0`, text over `8192` bytes, and any
  image over `1048576` bytes (`BLOBS_BYTES_MAX`, reason `"blob too large"`).
- Transport errors: non-`OK` outcomes fail `"blob fetch failed"` unless `OUTCALL_OUTCOME_TOO_LARGE`, and non-200 HTTP
  responses fail `"blob fetch failed"` unless `413`; both too-large cases use `"blob too large"`. Missing response
  bytes in the blob store fail `"blob missing"`.
- Text reply bodies over `51200` bytes (`8192 * 6 + 2048`) fail `"blob too large"` before parsing. Image reply bodies
  over `6293504` bytes (`1048576 * 6 + 2048`) fail the same way.
- Decoded text blob must be a JSON object mapping the closed field names (`title`, `short_text`, `body_text`,
  `event_date`, `event_time`, `lineup`, `dress_code`, `ticket_note`, `event_url`) to strings. Plain text, non-object
  JSON, unknown fields, or wrong value types fail the job before any step with `"bad content"`.
- Every decoded character must be one the key plan types without a number (`key_plan_goes_in`,
  `systems/desk/shared/key_plan/README.md`): printable US ASCII and the characters of the right Alt layer, which hold
  the Bulgarian letters. Line breaks, tabs, controls, the marks that turn text around, emoji, `ѝ` and every other
  character that needs a number fail the job before any step with `"text not typeable"` and the total count. The count
  and the key at an index come from the same key plan.
- The image answer uses the same envelope. Its decoded `text` bytes are the image bytes, checked against the claimed
  image hash and byte size. The club has no image answer yet: `docs/posting/content.md` forbids image bytes in the
  club's blob store and the club refuses jobs with images.
- Failure emits `work.club_fail_detail` and `work.content_failed`; `club_calls` formats the report reason.
- The real club `desk_blob` answer is produced by `systems/posting/assist/desk_ask` and pinned by
  `apps/club/app/tests/club_manual_desk_blob_test.c` test `manual_and_desk_blob_through_endpoint`. It returns the raw
  approved text in `result.content[0].text`; plain post text fails the closed object shape with `"bad content"`.

## State mapping

While `content_bind` holds a job, `outcall.answered_headers` (and the legacy `outcall.answered` on replay) records
each target content hash to the verified reply
envelope's blob hash: one text pair (`stored_text_hash` -> `stored_text_envelope`) and one image pair per slot
(`stored_image_hash` -> `stored_image_envelope`), exposed as `cbind_stored_text_envelope` and
`cbind_stored_image_envelope`. The application decodes the envelope on demand from the blob store when staging media
or answering guest blob-key events, so decoded content never enters the event log. Failed answers, failed media
staging and failed jobs clear the stored pairs and their hashes.

## Media staging

After all blobs pass verification, if `image_count > 0`, `content_bind` emits `work.media_stage_wanted` and waits for
`work.media_staged`. Only a matching success with `image_count == job.image_count` emits `work.run_wanted`.

## State limits

- Max text blob: `8192` bytes; max text reply body: `51200` bytes.
- Max image blob fetched through `lib/drv/blobs`: `1048576` bytes (catalog allows `16777216`); max image reply body:
  `6293504` bytes.
- Max images per job: `4`.
- Max text fields per blob: `9`.
- Decoded JSON string work buffer: at least `16384` bytes (first `8192` decoded text, rest scratch).

## Tests

- `tests/content_bind_test.c`, `tests/content_bind_reply_test.c`, `tests/content_bind_headers_test.c`: module flow,
  reply parsing and request header tests.
- `tests/content_bind_audit_kit.c`: shared event bench for the audit tests.
- `tests/content_bind_audit_answer_test.c`: envelope and body refusal tests.
- `tests/content_bind_audit_state_test.c`: transport, refusal code, state and stale reply tests.
- `tests/content_bind_audit_flow_test.c`: precheck, job, config, request argument and media staging tests.
- `tests/content_bind_audit_reply_test.c`, `tests/content_bind_audit_parse_test.c`: parser and helper refusal tests.
- `tests/content_bind_fuzz.c`, `tests/content_bind_audit_fuzz_event.c`: parser and event fuzz target.
