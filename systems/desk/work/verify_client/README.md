# desk work verify_client module

Pure event-sourced client of the vision verifier in `systems/desk/work`.
It folds `work.screen_checks_loaded`, `work.control_checks_loaded`, `work.playbook_loaded`, `work.run_started`,
`work.guest_screen_frame`, `work.guest_landmark_wanted`, `work.verify_asked`, `work.verify_replied`,
`work.preview_asked`, `work.guest_console_locked`, `guest.console_unlocked`, `work.guest_screen_refused`,
`work.tick`, `framecheck.done` and `framecheck.wanted`, answers a step, control or landmark question from its
playbook's local checks first, and asks the vision model through `outcall.queue` service `3` operation `1` only when
the local checks fall back.
It builds the model request through a codec table, parses the answer through the same table, and emits
`framecheck.wanted`, `work.verify_replied` and `work.verify_usage`.
It holds no writable static data, performs no I/O, reads no clock, and calls no other module.

## Local screen checks

`work.screen_checks_loaded` carries a playbook hash and 1..128 `work_screen_check` records.
The fold keeps the newest set that `screen_rules_valid` accepts for `WORK_STEPS_MAX` (64) steps, with
its playbook hash; an invalid set is ignored and increments `invalid_count`. `work.run_started` stores
the active run's id and playbook hash and resets that run's local counters. `work.guest_screen_frame`
caches the last frame's hash and byte length so a model fallback keeps the same frame length as the
unchanged model path. A `work.verify_asked` uses
the local path only when its run id matches, its run's playbook hash equals the loaded set's hash, it is
not a read-back question (`WORK_QID_READBACK_OUTCOME`), its run id is not `WORK_LANDMARK_RUN_ID`, and
`screen_rules_first` finds a record for its step. Only then may its question code be `WORK_QID_NONE` (0);
every other question still requires code 1..8.

On the local path the ask emits `framecheck.wanted` for the first record with the next request number
and creates no outside call. `framecheck.done` for the pending request number is classified by
`screen_rules_after`:

- `PASS` (`MATCH` 1) emits `work.verify_replied` with the ask's question kind, `WORK_VERIFY_YES`, the asked
  frame hash and question code.
- `NEXT_LOCAL` emits `framecheck.wanted` for the next local record of the screen step.
- `ASK_MODEL` starts the model path for that question (one `outcall.want` when a codec is present).
- `ANSWER_NO` emits `work.verify_replied` with `WORK_VERIFY_NO`.

Error outcomes 2..7 fall to the next local check, then to the model or to no. A done with no pending
request or another request number is ignored. Only one local request is pending at a time; another
local ask while one is pending is ignored. Without a loaded set or for another playbook hash the module
takes the unchanged model path. Read-back questions always take the old path.

## Landmark questions

The fold of `work.playbook_loaded` remembers the first step index whose flags have `WORK_STEP_FLAG_LANDMARK` or
whose question code is `WORK_QID_SESSION_ALIVE`, for up to 8 playbook hashes (oldest entry replaced). The
fold of `work.guest_landmark_wanted` remembers the open request's playbook hash; it is cleared by the events
that end a landmark check in `landmark_check`: a matching landmark `work.verify_replied`, `work.run_started`,
`work.guest_console_locked`, `guest.console_unlocked`, `work.guest_screen_refused`, a playbook without the
landmark step, a clock or work tick timeout, and `EV_KIND_STARTED`.

`verify_client_landmark_step` gives the same first step index for a playbook that is not loaded yet, so that a loader
can refuse one whose step looks at another screen than the landmark.

`verify_client_landmark_judge` says who answers the landmark question for a playbook hash: `PICTURE` (2, a stored picture
of the landmark step is loaded), `MODEL` (1, the step is known and has no picture), or `NOBODY` (0, no loaded playbook with
that hash checks a landmark).

A `work.verify_asked` with `run_id` `WORK_LANDMARK_RUN_ID`, an open request hash equal to the loaded set's
playbook hash, and a local record at the remembered landmark step takes the local path. Its pending request
uses `WORK_QKIND_LANDMARK` and selects records at the remembered landmark step. Every reply carries
`WORK_QKIND_LANDMARK`, the ask's `run_id` and `step_index`; `ASK_MODEL` then runs the model path, while
`ANSWER_NO` replies `WORK_VERIFY_NO`. A stored picture that says no is final here: after a `NO_MATCH` of any of the records the model is
never asked, it is asked only when no comparison came about (outcomes 3..7). Without matching records, without an open request, or for another
playbook hash the model path bytes are unchanged. Landmark checks do not change the run's local counters.

The run's counters `local_asked`, `local_matched`, `local_model` and `local_no` count local step screen and
control crop requests asked, local `MATCH` answers, model fallbacks and no answers. A `work.run_started` resets them
for the new active run; they remain readable for the last run after it ends.

## Control questions

`work.control_checks_loaded` carries a playbook hash and 1..64 `work_control_check` records, one per `move` step.
The fold keeps the newest set that `work_control_checks_valid` accepts and whose `step_index` values are below
`WORK_STEPS_MAX` (64), with its playbook hash; an invalid set is ignored and increments `invalid_count`.

A `work.verify_asked` with `WORK_QID_LOCATE_CONTROL` takes the control path only for the active run when its run id is
not `WORK_LANDMARK_RUN_ID`, its run's playbook hash equals the loaded control set's hash, and a record has its
`step_index`. Without such a record, or for another hash, the question takes the unchanged old path.

With a crop, the control path emits `framecheck.wanted` with `FRAMECHECK_KIND_CROP`, the record's rectangle,
`tol_pct`, `delta` and `crop_hash`. `MATCH` replies `work.verify_replied` with `WORK_VERIFY_POINT` and the point at
the rectangle's centre (`left + width / 2`, `top + height / 2`), with no outside call. A miss or an error outcome,
or a record without a crop, then checks the record's fallback: `WORK_QID_LOCATE_CONTROL` builds the model question
with `"label"` set to the record's label and takes the model path, whose `point` answer passes through
`verify_answer` unchanged; without the fallback the module replies `WORK_VERIFY_NO`. A record with only the
fallback goes straight to the model. `MATCH` replies pass the point coordinates to `work.run` and count as found
locally; fallback to the model counts as found by the model; the no-fallback reply counts as not found.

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
| State size | 28,712 B (`codec` 8, 8 slots of 168 B, pending 128, run 56, checks 12,328, controls 14,416, frame 40, landmark 368) |
| Landmark playbooks | 8 (`VERIFY_CLIENT_LANDMARK_PLAYBOOKS`) |
| Scratch | 20,736 B (`question` 4,096 B, codec scratch 8,192 B, tail 8,192 B, built 248 B) |
| Frame blob | 1..1,048,576 B |
| Field blob | 0..8,192 B |
| Answer body | 0..65,536 B |
| Service / operation | 3 / 1 |
| Budget | 5,000 ms |
| Timeout ticks | default 5, bounds 1..60 from `work.verify_timeout_set` |

Questions use the fixed full frame region `[0,0,1280,800]`. Targetless questions pass no target,
`preview_matches` passes the field code, and `locate_control` passes the control record's label. `choose_next_step`
needs a step list that the ask events do not carry, so its request build refuses and a question without a control
record or with another hash also refuses its `locate_control` request and times out.

## Failure cases

- Invalid `work.screen_checks_loaded`: ignored and counted; the previous valid set stays.
- Invalid `work.control_checks_loaded`: ignored and counted; the previous valid set stays.
- `framecheck.done` with no pending request or a stale request number: ignored, no emission.
- Question code 0 without a local record: ignored by both the fold and the handler.
- Missing codec on an `ASK_MODEL` or control fallback: no `outcall.want`, no request, no reply; the question times
  out in `work.verify`.
- Control crop miss with a `locate_control` fallback and a missing frame blob: the model request uses the cached
  frame length; a missing codec emits nothing.
- Control record with a crop and no fallback on a miss or error: replies `WORK_VERIFY_NO` with the ask frame hash.
- Control record with the fallback only: emits no `framecheck.wanted` and goes straight to the model path.
- Missing codec on the old path (no local set or another playbook hash): no `outcall.want`, no request,
  no reply; the question times out in `work.verify`.
- Landmark local path without an open request, with another request hash, or without a landmark step record:
  takes the old model path.
- Missing, empty or oversized frame blob, or missing/oversized field blob, or a full 8-slot table: no
  outside call is queued; the question times out.
- The request codec fails or emits out-of-range parts: `outcall.result` is `REFUSED`, exchanged 0.
- A driver failure (`outcome != 0`) or missing answer body: no `work.verify_replied` or
  `work.verify_usage`; `outcall.result` closes the call with the mapped driver outcome.
- Refused answer flag: `WORK_VERIFY_REFUSED` (9) and the codec token counts.
- Malformed envelope, `verify_answer` refusal, extra text or any out-of-set answer:
  `WORK_VERIFY_BAD_REPLY` (8); usage carries the codec token counts (zero when the envelope failed).
- An answer after the timeout tick count emits no `work.verify_replied` or `work.verify_usage`.
- Restart (`EV_KIND_STARTED`) clears all slots and the pending local request and emits nothing for an
  in-flight call; a later old answer or done is ignored.

## Selectors

`verify_client_local_asked`, `verify_client_local_matched`, `verify_client_local_model`,
`verify_client_local_no` and `verify_client_local_run_id` report the active or last run's local check
counters and run id. `verify_client_checks_loaded` reports the loaded check set's playbook hash and
whether a valid set is loaded.

## Dependencies and helper

The module depends on the work and guest catalogs, the clock, framecheck and outcall catalogs, the event
contract and declaration, and `lib/base/core`.
It uses the stateless `screen_rules` helper for local screen check selection and classification, the
`verify_question` and `verify_answer` modules for request and answer codecs, and the sibling
`verify_client_rules` helper for event validation, limit arithmetic, control and landmark rules,
request envelope checks, answer body extraction and driver outcome mapping.
`verify_client_rules` holds no state, does no I/O and depends only on the work catalog and library
catalogs and contracts; its README lists its limits, failure cases and tests.

## Files

| File | Content |
|---|---|
| `verify_client.h` | codec table interface, state, limits, public module and state reader |
| `src/verify_client_internal.h` | internal helpers, scratch room layout |
| `src/verify_client_fold.c` | folds of asks, timeout, ticks, outcall want/go/answered/done, restart |
| `src/verify_client_local.c` | local check folds and handler, pending request, counters, run started |
| `src/verify_client_control.c` | control check fold, control crop request, fallback model, control counters |
| `src/verify_client_landmark.c` | landmark step and request folds, end events, timeout, landmark matching |
| `src/verify_client_select.c` | local check counter selectors |
| `src/verify_client_select_checks.c` | loaded check set playbook hash selector |
| `src/verify_client_on.c` | ask, go and answer handlers, request and reply building |
| `src/verify_client_glue.c` | descriptor, thunks, emit helpers |
| `tests/verify_client_bench.*` | two-module bench with the scripted codec and made-up envelope |
| `tests/verify_client_test.c` | pins, step/preview/read-back end to end, whole request bytes, no codec |
| `tests/verify_client_answer_test.c` | refused, bad reply, extra text, two questions, restart, timeout, failure, blob |
| `tests/verify_client_local_test.c` | local hash and crop checks, fallbacks, stale done, replay, counters |
| `tests/verify_client_control_test.c` | control crop point, label fallback, bad model point, no fallback, replay, counters |
| `tests/verify_client_landmark_test.c` | landmark local checks, model fallback, no answer, other hash, clearing, replay |
| `tests/verify_client_fuzz.c` | fuzz target over local checks, landmark, fallback and answer paths |
