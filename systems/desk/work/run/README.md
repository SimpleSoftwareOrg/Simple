# desk work run module

Pure event-sourced state machine that walks one playbook run at a time.
Holds no writable static data, performs no I/O, reads no clock, and calls no other module.
Stateless planning lives in `systems/desk/work/run_plan`: the state layout, readiness predicates, bound type requests, typed preview records, tick stops and stop/read-back payloads moved there.

## Step kinds against `docs/posting/playbooks.md`

`docs/posting/playbooks.md` section 1 and `lib/fmt/playbook` define the same six step kinds.
No `hover`, `scroll`, or `submit` step kind exists; submit is a `click` step carrying `WORK_STEP_FLAG_SUBMIT` at the gate.

| Kind | `playbooks.md` says | `work.run` emits (order) | `guest.input` sends to driver |
|---|---|---|---|
| `move` (1) | Move pointer to control center or model point; press nothing. | `step_started` (ACT), `guest_move_wanted`, CAPTURE. A locate move starts `step_started` (LOCATE), `guest_screen_wanted`; on its frame it asks `locate_control`, then a point inside the frame emits `guest_move_wanted` to that point and continues CAPTURE and CHECK. | 1..16 `driver_pointer_move` (4..18 ms). Zero buttons, keys. |
| `click` (2) | Left-click after prior `move`; submit only at open gate. | `step_started` (ACT), `guest_click_wanted` (left), CAPTURE. | 1..16 moves, left button down then up (25..90 ms). Zero keys. |
| `type` (3) | Type approved post field (9 names) key by key, paced. | `step_started` (ACT), `guest_type_wanted`, CAPTURE. | Key down/up per code point (20..85 ms). Zero buttons, moves. |
| `upload` (4) | Type staged shared-folder path (`image_1..4`), paced. | `step_started` (ACT), `guest_type_wanted`, CAPTURE. | Key down/up per code point (20..85 ms). Zero buttons, moves. |
| `key` (5) | Press one listed key (8 names); refuse page-leaving chords. | `step_started` (ACT), `guest_key_wanted`, CAPTURE. | One `driver_key` down then up (20..85 ms). Zero buttons, moves. |
| `wait` (6) | Wait up to `wait_ms` for screen checks; send no input. | `step_started` (CAPTURE), `guest_screen_wanted`. | Nothing (`guest.input` not invoked). Zero moves, buttons, keys. |

Fixed rows and remaining seams:
- `move`: without `WORK_STEP_FLAG_LOCATE` it is fixed to emit `work.guest_move_wanted` (no button, no flags).
  With `WORK_STEP_FLAG_LOCATE` it first captures a frame in `WORK_PHASE_LOCATE` and asks `locate_control`;
  the control crop then model lookup belongs to `verify_client`.
- `click`: sets `GUEST_INPUT_FLAG_SUBMIT` iff `WORK_STEP_FLAG_SUBMIT`. `work.run` does not re-check prior `move` (`lib/fmt/playbook` checks text).
- `type`: emits `text_ref` only for the 9 closed field names (else 0 bytes so `input` refuses `BAD_TEXT`). Field-value store is not yet built.
- `upload`: emits `text_ref` only for `image_1..image_4` (else 0 bytes). Shared-folder path resolution in `guest.input` is not yet built.
- `key`: passes `key_code` and `modifiers` from `work.playbook_mods_set` (kind 8264) only for the 8 closed
  entries from `docs/posting/playbooks.md` (`Enter`, `Tab`, `Shift+Tab`, `Escape`, `Backspace`, `ArrowDown`,
  `ArrowUp`, `Space`); otherwise emits `key_code = 0`, `modifiers = 0`. Old logs without `work.playbook_mods_set`
  fold with `modifiers = 0` for every step. `work.playbook_mods_set` rejects disallowed chords, mismatched
  hashes/counts, or non-zero modifiers on non-key steps with `WORK_REJECT_BAD_PLAYBOOK`.
- `wait`: skips `ACT` and sends no input. Local `hash`/`crop` checks before model fallback are not yet built.

## Behaviour

- **Playbook loading:** `work.playbook_loaded` carries the playbook hash, wait budget in ticks, step cap,
  gate step index, and a tail of 1..64 parsed `work_step` records.
  `run_pack_playbook` builds the event payload from a step array; `run_load_playbook` validates and stores
  a step array directly into caller-owned `run_state`.
  Loading a playbook while a run is active emits `work.rejected` (`WORK_REJECT_BUSY`, 1).
- **Single active run:** `work.site_start_allowed` starts one run (`work.run_started`) when no run is active,
  flags are valid, and the playbook hash matches.
  A second start while active emits `work.rejected` (`WORK_REJECT_BUSY`, 1).
- **Step walk:** each step moves through `WORK_PHASE_ACT` (1), `WORK_PHASE_CAPTURE` (2), and
  `WORK_PHASE_CHECK` (3); `wait` skips `ACT` and starts in `CAPTURE`. A `move` with `WORK_STEP_FLAG_LOCATE`
  starts in `WORK_PHASE_LOCATE` (4) with a frame capture and asks `WORK_QID_LOCATE_CONTROL` on that frame.
  A `WORK_VERIFY_POINT` inside `1280x800` emits `work.guest_move_wanted` to the point and continues to
  `CAPTURE` and `CHECK`; `WORK_VERIFY_NO`, any other answer, a point outside the frame, or the
  verify timeout stops the run with `WORK_STOP_CONTROL_MISSING` (11) and `WORK_NEXT_PERSON`.
  - `ACT` emits `work.step_started` and the guest request from the table above.
  - On `work.tick`, `ACT` advances to `CAPTURE` by emitting `work.guest_screen_wanted`.
  - On `work.guest_screen_frame`, preview steps emit `work.typed_content` and `work.typed_fields` (SHA-256
    hashes and lengths of `text_ref` values, no text) and wait for `work.preview_ended`; other steps emit
    `work.verify_asked` with the frame hash and closed question code.
  - On `work.verify_replied` with `WORK_QKIND_STEP` (1) (or legacy `work.verify_answered`), positive answers
    finish the step (`work.step_ended`) and advance the run.
    After a final submit step, `run` enters `RUN_STATE_WAIT_READBACK` (7) and waits for `work.readback_ended`
    (`LIVE` ends `WORK_RESULT_DONE`; otherwise `WORK_RESULT_UNKNOWN`, never submitting twice).
  - On `work.preview_ended`, failure emits `work.run_stop_detail` with `detail = fields_checked - 1` and
    stops the run before the gate.
  - Stopping before advancing to the next step emits `work.run_ended` without a `work.step_ended` for the
    unstarted step.
- **Caps:** every wait counts ticks delivered as `work.tick` against both step `cap_ticks` and run
  `wait_budget_ticks`; ticks in `WORK_PHASE_LOCATE` count against both caps too. Total steps started are
  checked against `step_cap` (default 64); a `move` counts as one step, not a click or submit. Screen
  mismatch retries on `WORK_QID_SCREEN_MATCHES` or `WORK_QID_NONE` are checked against `max_repeats`.
  A retry whose text or image is no longer bound stops with `WORK_STOP_UNEXPECTED_SCREEN`, like a first try.
  Hitting any cap stops with `WORK_STOP_CAP_REACHED` (4).
  See `systems/desk/guest/input/README.md` for what guest input caps count.
- **Console lock and verifier:** `work.guest_console_locked` stops immediately with
  `WORK_STOP_PERSON_AT_CONSOLE` (5). `WORK_VERIFY_UNAVAILABLE`, `WORK_VERIFY_BAD_REPLY`, or out-of-range
  answers stop with `WORK_STOP_VERIFIER_UNAVAILABLE` (6). `WORK_VERIFY_REFUSED` (9) stops at once with
  `WORK_STOP_VERIFIER_REFUSED` (10), never retried; at or after submit the run ends `UNKNOWN` with a person.
- **Submit gate, prepare-only, dry run:** steps marked `WORK_STEP_FLAG_SUBMIT` check the folded gate state
  from `work.gate_opened` / `work.gate_refused`. Only `WORK_STEP_CLICK` can carry `GUEST_INPUT_FLAG_SUBMIT`.
  If `WORK_RUN_FLAG_PREPARE_ONLY` is set, the run ends at the gate with `WORK_RESULT_WAITS_PERSON` (4).
  If `WORK_RUN_FLAG_DRY_RUN` is set, the submit step is skipped and the run ends with `WORK_RESULT_DONE` (1).
  Otherwise, a closed or absent gate stops with `WORK_STOP_SUBMIT_GATE_CLOSED` (7).
- **Restart and stop requests:** when `EV_KIND_STARTED` arrives with a run in flight, no further step is taken
  and the run ends as `WORK_RESULT_UNKNOWN` (3) with `WORK_NEXT_READBACK` (1).
  While waiting for read-back, `work.tick` counts against `readback_wait_ticks` (default 600, bounds 1..86400
  via `work.readback_wait_set`); expiry ends `WORK_RESULT_UNKNOWN` (3), `WORK_STOP_CAP_REACHED` (4),
  `WORK_NEXT_PERSON` (2) without submitting again.
  `work.run_stop_wanted` stops an active matching run before its next step. Reason 4 (the post may not go out) leaves
  a run alone that has already started its submit step, so that the read-back can still find the link.
- **Old stored logs:** `work.guest_click_wanted` (8223) and `guest.input_click_wanted` (4096) keep their
  indices, names, and layouts. `run_state` layout is unchanged, so a pre-fix log whose `move` step recorded
  `work.guest_click_wanted` folds to the same state as before without re-running handlers.

## Stop reasons (closed list, pinned by value)

1. `WORK_STOP_LANDMARK_FAILED` (1)
2. `WORK_STOP_UNEXPECTED_SCREEN` (2)
3. `WORK_STOP_PREVIEW_DIFFERS` (3)
4. `WORK_STOP_CAP_REACHED` (4)
5. `WORK_STOP_PERSON_AT_CONSOLE` (5)
6. `WORK_STOP_VERIFIER_UNAVAILABLE` (6)
7. `WORK_STOP_SUBMIT_GATE_CLOSED` (7)
8. `WORK_STOP_MONITOR_DOWN` (8)
9. `WORK_STOP_VM_GONE` (9)
10. `WORK_STOP_VERIFIER_REFUSED` (10)
11. `WORK_STOP_CONTROL_MISSING` (11)

## Selectors

`run_is_active`, `run_active_id`, `run_current_step`, `run_current_phase`, `run_current_state`,
`run_last_result`, `run_last_stop_reason`, `run_last_stop_detail`, `run_last_next_action`,
`run_waiting_readback`, `run_readback_wait_limit`, `run_gate_is_open`,
`run_console_is_locked`, `run_step_attempts`, `run_steps_taken`, `run_step_wait_ticks`,
`run_total_wait_ticks`.
