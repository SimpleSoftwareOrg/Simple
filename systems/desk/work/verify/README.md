# desk work verify module

Pure event-sourced module implementing the preview check, submit gate, prepare-only and dry-run
decisions, and post-submit or unknown-outcome read-back for `systems/desk/work`.
Holds no writable static data, performs no I/O, reads no clock, and calls no other module.

## Behaviour

- **Preview check:** `work.preview_fields` carries the frame hash and 1..12 approved field references
  (field code and 32-byte SHA-256 hash only; raw field bytes are never stored in an entry).
  The module emits one `work.preview_asked` (`WORK_QID_PREVIEW_MATCHES`, 5) per field, one at a time.
  When `work.typed_fields` has been folded for the run, `work.preview_fields` is compared field by field
  against `typed_fields` before asking the verifier; a mismatch refuses the gate and emits
  `work.preview_ended` with `WORK_STOP_PREVIEW_DIFFERS` (3) and `fields_checked = index + 1`.
  Only `work.verify_replied` with `WORK_QKIND_PREVIEW` (2) (or legacy `work.verify_answered`) and
  `WORK_VERIFY_YES` (1), `WORK_VERIFY_NO` (2), or `WORK_VERIFY_REFUSED` (9) for the matching frame hash and
  question code are accepted; any other answer counts as `WORK_STOP_VERIFIER_UNAVAILABLE` (6).
  Gate decision events (`work.gate_opened` / `work.gate_refused` / `work.gate_result`) are emitted before
  `work.preview_ended` so `work.run` folds the gate state first.
  All fields `yes` passes the preview (`work.preview_ended` with `passed = 1`).
  Any `no` fails with `WORK_STOP_PREVIEW_DIFFERS` (3) and the failing `field_code`.
  A refusal fails with `WORK_STOP_VERIFIER_REFUSED` (10) and the current field code.
- **Submit gate:** evaluates all four conditions and emits `work.gate_opened` or `work.gate_refused`
  (plus `work.gate_result` with frame hash and sub-reason):
  1. Preview check of this run passed (`WORK_GATE_REFUSE_PREVIEW`, 2).
  2. No console lock seen since preview began and console not locked (`WORK_GATE_REFUSE_LOCKED`, 4).
  3. Approval `content_hash` equals `work.typed_content` hash (`WORK_GATE_REFUSE_APPROVAL`, 3).
  4. Not prepare-only and not dry run (`WORK_GATE_REFUSE_NOT_READY`, 1).
  The gate opens at most once per run and closes on the first submit `work.step_started`
  (`VERIFY_GATE_USED`, 5), on console lock, on run end, or on restart.
- **Prepare-only and dry run:** at the gate, prepare-only emits `work.gate_refused` (1) and
  `work.gate_result` with `WORK_GATE_RES_WAITS_PERSON` (3), sub-reason `WORK_GATE_SUB_PREPARE_ONLY` (6),
  `WORK_NEXT_PERSON` (2), and the frame hash of the filled form.
  Dry run emits `work.gate_refused` (1) and `work.gate_result` with `WORK_GATE_RES_DONE_DRY` (4) and
  sub-reason `WORK_GATE_SUB_DRY_RUN` (5).
- **Read-back:** starts after a submit `work.step_ended` (`OK` or `UNKNOWN`) or after any
  `work.run_ended` with `WORK_RESULT_UNKNOWN` (3) or `WORK_NEXT_READBACK` (1).
  Validation, preview field matching, packing and limit arithmetic live in the `verify_rules` helper.
  Walks the second step list loaded by `work.readback_loaded` (max 16 steps; any step with
  `WORK_STEP_FLAG_SUBMIT` is refused), captures a frame, and asks `WORK_QID_READBACK_OUTCOME` (7).
  `WORK_VERIFY_PRESENT` (4) ends `WORK_RB_RES_LIVE` (1) with the address from `work.readback_address`.
  `WORK_VERIFY_ABSENT` (5) retries up to `max_tries` (default 3) spaced `spacing_ticks` (default 60)
  apart, then ends `WORK_RB_RES_UNKNOWN` (2) with `WORK_NEXT_PERSON` (2).
  `WORK_VERIFY_AMBIGUOUS` (6) or any invalid answer ends `UNKNOWN` asking a person.
  `WORK_VERIFY_REFUSED` (9) ends `UNKNOWN` with `WORK_STOP_VERIFIER_REFUSED` (10) and asks a person.
  `work.verify_replied` with `WORK_QKIND_READBACK` (3) (or legacy `work.verify_answered`) carries the
  read-back answer.
  Read-back emits `work.guest_move_wanted` for `WORK_STEP_MOVE` (never `click`), rejects unlisted
  `type`/`upload` refs as 0 bytes, passes 0 for unlisted `key` codes (never turning 0 into `Enter`), and
  never emits `GUEST_INPUT_FLAG_SUBMIT` or `work.gate_opened`.
  To avoid an `evplan` cycle and stay within the 32,768-byte static step budget, `work.step_ended` and
  `work.run_ended` suppress missing-readback `work.readback_ended` when no read-back playbook is loaded;
  `EV_KIND_STARTED` emits it on restart.

## Limits

- Preview fields per check: 1..12 (`WORK_PREVIEW_FIELDS_MAX`).
- Field codes: 1..10 (`title`, `short_text`, `body_text`, `event_date`, `event_time`, `lineup`,
  `dress_code`, `ticket_note`, `event_url`, `image_count`).
- Read-back steps: 1..16 (`WORK_READBACK_STEPS_MAX`).
- Read-back tries: default 3, max 16; spacing: default 60 ticks, max 3600 ticks.
- Read-back address URL: max 512 bytes (`WORK_READBACK_URL_MAX`).

## Selectors

`verify_is_active`, `verify_active_run_id`, `verify_gate_state`, `verify_gate_refuse_reason`,
`verify_gate_opened_once`, `verify_gate_is_open`, `verify_preview_state`, `verify_preview_field_count`,
`verify_preview_field_result`, `verify_preview_failed_field`, `verify_readback_state`,
`verify_readback_tries`, `verify_readback_max_tries`, `verify_readback_spacing_ticks`,
`verify_readback_step`, `verify_readback_result`, `verify_readback_url_len`, `verify_readback_url`,
`verify_console_locked_since_preview`, `verify_has_typed_hash`, `verify_has_typed_fields`.
