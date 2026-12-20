# desk work run module

Pure event-sourced state machine that walks one playbook run at a time.
Holds no writable static data, performs no I/O, reads no clock, and calls no other module.

## Behaviour

- **Playbook loading:** `work.playbook_loaded` carries the playbook hash, wait budget in ticks, step cap,
  gate step index, and a tail of 1..64 parsed `work_step` records (kind, target, text reference, expected
  landmark, wait cap, repeat cap, optional question code, flags).
  `run_pack_playbook` builds the event payload from a step array; `run_load_playbook` validates and stores
  a step array directly into caller-owned `run_state`.
  Loading a playbook while a run is active emits `work.rejected` (`WORK_REJECT_BUSY`, 1).
- **Single active run:** `work.site_start_allowed` (emitted internally by `work.site_rest` after checking
  `work.run_wanted`) starts one run (`work.run_started`) when no run is active, flags are valid, and the
  playbook hash matches.
  A second start while active emits `work.rejected` (`WORK_REJECT_BUSY`, 1).
- **Step walk:** each step moves through `WORK_PHASE_ACT` (1), `WORK_PHASE_CAPTURE` (2), and
  `WORK_PHASE_CHECK` (3):
  - `ACT` emits `work.step_started` and the guest input request (`guest.input_click_wanted`,
    `guest.input_type_wanted`, or `guest.input_key_wanted`). `move` and `click` both emit
    `guest.input_click_wanted` with `GUEST_BTN_LEFT` because `desk.guest` has no external move-only entry.
    `wait` steps skip `ACT` and start directly in `CAPTURE`.
  - On `work.tick`, `ACT` advances to `CAPTURE` by emitting `guest.screen_wanted`.
  - On `guest.screen_frame`, preview steps emit `work.typed_content` and `work.typed_fields` (SHA-256 hashes
    and lengths of `text_ref` values, no text) and wait for `work.preview_ended`; other steps emit
    `work.verify_asked` with the frame hash and closed question code.
  - On `work.verify_replied` with `WORK_QKIND_STEP` (1) (or legacy `work.verify_answered`), positive answers
    finish the step (`work.step_ended`) and advance the run.
    After a final submit step, `run` enters `RUN_STATE_WAIT_READBACK` (7) and waits for `work.readback_ended`
    (`LIVE` ends `WORK_RESULT_DONE`; otherwise `WORK_RESULT_UNKNOWN`, never submitting twice).
  - On `work.preview_ended`, failure emits `work.run_stop_detail` with `detail = fields_checked - 1` and
    stops the run before the gate.
  - Stopping before advancing to the next step emits `work.run_ended` without a `work.step_ended` for the
    unstarted step.
- **Caps:** every wait counts ticks delivered as `work.tick` events against both the step `cap_ticks` and
  the run `wait_budget_ticks`. Total steps started are checked against `step_cap` (default 64).
  Screen mismatch retries on `WORK_QID_SCREEN_MATCHES` are checked against `max_repeats`.
  Hitting any cap stops the run with `WORK_STOP_CAP_REACHED` (4).
- **Console lock and verifier:** `guest.console_locked` stops immediately with `WORK_STOP_PERSON_AT_CONSOLE` (5).
  `WORK_VERIFY_UNAVAILABLE`, `WORK_VERIFY_BAD_REPLY`, or out-of-range answers stop with
  `WORK_STOP_VERIFIER_UNAVAILABLE` (6).
- **Submit gate, prepare-only, dry run:** steps marked `WORK_STEP_FLAG_SUBMIT` check the folded gate state
  from `work.gate_opened` / `work.gate_refused`.
  If `WORK_RUN_FLAG_PREPARE_ONLY` is set, the run ends at the gate with `WORK_RESULT_WAITS_PERSON` (4).
  If `WORK_RUN_FLAG_DRY_RUN` is set, the submit step is skipped and the run ends with `WORK_RESULT_DONE` (1).
  Otherwise, a closed or absent gate stops with `WORK_STOP_SUBMIT_GATE_CLOSED` (7).
- **Restart and stop requests:** when `EV_KIND_STARTED` arrives with a run in flight (at `ACT`, `CAPTURE`, or `CHECK`),
  no further step is taken and the run ends as `WORK_RESULT_UNKNOWN` (3) with `WORK_NEXT_READBACK` (1).
  While waiting for read-back, `work.tick` counts against `readback_wait_ticks` (default 600, bounds 1..86400 via
  `work.readback_wait_set`); expiry ends `WORK_RESULT_UNKNOWN` (3), `WORK_STOP_CAP_REACHED` (4), `WORK_NEXT_PERSON` (2)
  without submitting again.
  `work.run_stop_wanted` stops an active matching run before its next step (`WORK_RESULT_STOPPED` before submit,
  `WORK_RESULT_UNKNOWN` with `WORK_NEXT_PERSON` at submit or while waiting for read-back).

## Stop reasons (closed list, pinned by value)

1. `WORK_STOP_LANDMARK_FAILED` (1)
2. `WORK_STOP_UNEXPECTED_SCREEN` (2)
3. `WORK_STOP_PREVIEW_DIFFERS` (3)
4. `WORK_STOP_CAP_REACHED` (4)
5. `WORK_STOP_PERSON_AT_CONSOLE` (5)
6. `WORK_STOP_VERIFIER_UNAVAILABLE` (6)
7. `WORK_STOP_SUBMIT_GATE_CLOSED` (7)

## Selectors

`run_is_active`, `run_active_id`, `run_current_step`, `run_current_phase`, `run_current_state`,
`run_last_result`, `run_last_stop_reason`, `run_last_stop_detail`, `run_last_next_action`,
`run_waiting_readback`, `run_readback_wait_limit`, `run_gate_is_open`,
`run_console_is_locked`, `run_step_attempts`, `run_steps_taken`, `run_step_wait_ticks`,
`run_total_wait_ticks`.
