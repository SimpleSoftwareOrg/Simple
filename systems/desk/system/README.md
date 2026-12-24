# desk system composition root

Declares `desk_system` (system number 8) with its two subsystems (`guest` in slot 1 with 4 instances, `work` in slot 2
with 11 instances including `club_calls`, `outcall.queue` and `verify_client`), fail-closed initial states, 78 declared
inputs, and 69 external outlets. The `guestmon` and `consolelock` library entries are appended to the catalog and bound
here as inputs and outlets, so both drivers push into the desk log through the ordinary inlet. The
`outcall.request_headers`, `outcall.answered_headers` and `framecheck.wanted` / `framecheck.done` library entries are
appended to the catalog and bound here as outlets and inputs; `work.screen_checks_loaded` and
`work.control_checks_loaded` are declared inputs so the playbook's local screen checks and control checks reach
`work.verify_client`. Step budget is 4,194,304 bytes and inbox budget is 131,072
bytes.

`work.verify_client` consumes step and landmark questions, folds `work.playbook_loaded`,
`work.run_started`, `work.screen_checks_loaded`, `work.control_checks_loaded`, `work.guest_landmark_wanted`, `work.verify_replied`,
`work.guest_console_locked`, `guest.console_unlocked` (bound through its single slot), `work.guest_screen_refused`,
`work.tick` and `framecheck.done`, answers local hash and crop checks with `framecheck.wanted` first, and falls
back to the vision model path through `outcall.queue` only on `ASK_MODEL`. A landmark question whose open
request hash matches the loaded set and whose landmark step has local records answers locally with
`WORK_QKIND_LANDMARK`; read-back questions keep the old model path. A `locate_control` question with a matching control
record uses the control crop first and falls back to the model with the record's label.

See [../README.md](../README.md) for the full route table, cross-subsystem bridge seam, and what stays external.
