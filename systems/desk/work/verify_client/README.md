# desk work verify_client module

Pure event-sourced client of the vision verifier in `systems/desk/work`.
It folds `work.verify_asked` and `work.preview_asked`, queues one outside call per question on
`outcall.queue` as service `3` operation `1`, builds the request through a codec table, parses the
answer through the same table, and emits `work.verify_replied` and `work.verify_usage`.
It holds no writable static data, performs no I/O, reads no clock, and calls no other module.

## Codec table

The composition root chooses one const `verify_client_codec` table. Production code has no codec: the
system registers the module with `codec == NULL`, and questions then emit nothing and time out in
`work.verify` as before. The two function pointers are the only service-specific code:

- `build_request(input, scratch, scratch_bytes, out)` fills `out->fixed` (`outcall.request_blobs`) and
  writes the tail into `out->tail` (`method`, `host`, `path`, `type`, `auth`, `capture`, `body`), setting
  `out->tail_bytes`. The module zeroes `out` and sets `out->tail` and `out->tail_cap` before the call,
  then fills `fixed.starts`, `go_seq`, `start_by_us`, `deadline_us` and `budget_ms` from the go event.
  The input carries the question object (`question_code`, `question_kind`, `field_code`, `prefix`,
  `suffix`), the frame blob reference, the preview field blob reference (zero for other questions), the
  service credential name `DESK_VERIFIER_KEY` as a template name only, and the go envelope fields.
- `parse_answer(input, out)` reads the answer body slice and sets `out->reply` (a slice inside the body or
  the scratch), `tokens_in`, `tokens_out` and `refused`. Returning false is a bad reply.

The request body is a `cred` template split into `blob_count + 1` chunks. The frame is blob 0 with
`base64` encoding; for preview the field text is blob 1 with `json_string` encoding between the question
prefix and suffix. The credential is named by template, never stored or filled here.

## Stored data and limits

No byte of the reply text, the frame blob or the field text is written to any emitted entry.
Emitted entries store only codes, hashes, lengths, run and step ids, point coordinates, token counts and
the request template (question prefix/suffix, no field text, blob hashes and lengths).
A reply body is read from the blob store or the answer tail, passed to the codec and parsed by
`verify_answer`; its bytes stay in scratch only.

| Limit | Value |
|---|---|
| State size | 856 B (`VERIFY_CLIENT_QUEUE` slots of 104 B, 8 slots) |
| Scratch | 20,736 B (`question` 4,096 B, codec scratch 8,192 B, tail 8,192 B, built 248 B) |
| Frame blob | 1..1,048,576 B |
| Field blob | 0..8,192 B |
| Answer body | 0..65,536 B |
| Service / operation | 3 / 1 |
| Budget | 5,000 ms |
| Timeout ticks | default 5, bounds 1..60 from `work.verify_timeout_set` |

Questions use the fixed full frame region `[0,0,1280,800]`. Targetless questions pass no target and
`preview_matches` passes the field code. `locate_control` and `choose_next_step` need a label or step list
that the ask events do not carry, so their request build refuses and those questions time out.

## Failure cases

- Missing codec: no `outcall.want`, no request, no reply; the question times out in `work.verify`.
- Missing, empty or oversized frame blob, or missing/oversized field blob, or a full 8-slot table: no
  outside call is queued; the question times out.
- The request codec fails or emits out-of-range parts: `outcall.result` is `REFUSED`, exchanged 0.
- A driver failure (`outcome != 0`) or missing answer body: no `work.verify_replied` or
  `work.verify_usage`; `outcall.result` closes the call with the mapped driver outcome.
- Refused answer flag: `WORK_VERIFY_REFUSED` (9) and the codec token counts.
- Malformed envelope, `verify_answer` refusal, extra text or any out-of-set answer:
  `WORK_VERIFY_BAD_REPLY` (8); usage carries the codec token counts (zero when the envelope failed).
- An answer after the timeout tick count emits no `work.verify_replied` or `work.verify_usage`.
- Restart (`EV_KIND_STARTED`) clears all slots and emits nothing for an in-flight call; a later old
  answer is ignored.

## Files

| File | Content |
|---|---|
| `verify_client.h` | codec table interface, state, limits, public module and state reader |
| `src/verify_client_internal.h` | internal helpers, scratch room layout |
| `src/verify_client_fold.c` | folds of asks, timeout, ticks, outcall want/go/answered/done, restart |
| `src/verify_client_on.c` | ask, go and answer handlers, request and reply building |
| `src/verify_client_glue.c` | descriptor, thunks, emit helpers |
| `tests/verify_client_bench.*` | two-module bench with the scripted codec and made-up envelope |
| `tests/verify_client_test.c` | pins, step/preview/read-back end to end, whole request bytes, no codec |
| `tests/verify_client_answer_test.c` | refused, bad reply, extra text, two questions, restart, timeout, failure, blob |
| `tests/verify_client_fuzz.c` | fuzz target over the answer path |
