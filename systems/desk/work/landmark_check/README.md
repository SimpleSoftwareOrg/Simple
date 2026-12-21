# desk work landmark_check module

Pure event-sourced module that runs the bridged console landmark check for `systems/desk/work`.
Holds no writable static data, performs no I/O, reads no clock, and calls no other module.

## Behaviour

- **Request:** `work.guest_landmark_wanted` (bridged from `guest.console_landmark_wanted`) starts a check only
  while the console is locked, no run is active, and no check is open. `check_id` and `site_id` must be non-zero.
  A matching loaded playbook with a landmark step (`WORK_STEP_FLAG_LANDMARK` or `WORK_QID_SESSION_ALIVE`)
  captures a frame, while a matching playbook without one is ignored.
  If the playbook is not loaded yet, the check waits in `PENDING` and starts when the matching
  `work.playbook_loaded` arrives. Up to 8 playbooks are remembered by hash.
- **Capture:** emits `work.guest_screen_wanted` with the landmark sentinel step
  (`GUEST_SCREEN_LANDMARK_STEP`, 2147483647) and `short_lived = 1`.
  `guest.screen` accepts that sentinel while locked, and the app allows it while the console lock driver is free.
  A refused capture ends the check with a failed `work.guest_landmark_checked`.
- **Verifier question:** a `work.guest_screen_frame` with the sentinel step emits `work.verify_asked` carrying the
  frame hash, `WORK_LANDMARK_RUN_ID` (2147483647), `WORK_LANDMARK_STEP_INDEX` (0), and
  `WORK_QID_SESSION_ALIVE`, then wakes the clock.
- **Answer:** `work.verify_replied` with `WORK_QKIND_LANDMARK` (4), `WORK_QID_SESSION_ALIVE`, and the matching
  frame hash emits `work.guest_landmark_checked` with `passed = 1` only for `WORK_VERIFY_YES` (1), otherwise
  `passed = 0`. Other replies are ignored.
- **Timeout and cancellation:** an unanswered question expires after `work.verify_timeout_set` ticks
  (default 5, bounds 1..60) counted on `clock.tick` or legacy `work.tick` and emits a failed
  `work.guest_landmark_checked`. Console lock, unlock, run start, and restart cancel an open check;
  a lock during an open check blocks new requests until unlock.
- **Isolation:** `work.run`, `work.verify`, and `work.evidence` ignore landmark sentinel frames and replies,
  so control check traffic cannot alter run state, verify state, or evidence.

## Limits

- Playbooks remembered: 8 (`LANDMARK_CHECK_PLAYBOOKS_MAX`).
- Verify timeout: default 5 ticks, bounds 1..60.
- Frame request: `short_lived = 1`, sentinel step 2147483647.

## Selectors

`work.landmark_check` returns `landmark_check_state`; helpers expose phase (`IDLE`, `PENDING`, `FRAME`, `VERIFY`),
`check_id`, `site_id`, run-active, console-unlocked, timeout ticks, wait ticks, and whether a playbook hash is known.
