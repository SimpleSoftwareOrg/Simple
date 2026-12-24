# apps/desk/ctl: desk settings applier, status file, and observer

`apps/desk/ctl` applies loaded desk settings to the event log, renders and writes the worker status file, and observes
driver and work events for status. It performs no allocation. The control spool request codec and processor live in
`apps/desk/ctl_spool`; its header also holds the shared desk control state types.

## Playbook checks and local screen checks

After a settings file parses and its playbook converts, `desk_ctl_settings_load` calls
`desk_ctl_playbook_crops_ok`. Before any playbook event is pushed, every listed crop blob in
`desk_ctl_parsed.crop_blobs`, including a control's crop blob, is looked up with `blobs_window` on the app blob store.
No blob byte is copied. A missing blob, or one whose length is not the expected `width * height * 3`, refuses the
whole playbook on the settings refusal path: `settings_errors` increments, `settings_error_line` is `0`, and
`settings_error_reason` is `crop_blob_missing:<hash>` or `crop_blob_size:<hash>` with the blob hash in lowercase hex.
Nothing of that playbook is pushed.

When the active playbook has at least one local screen check record, `desk_ctl_playbook_checks_sync` pushes
`work.screen_checks_loaded` after `work.playbook_loaded` and `work.playbook_mods_set` when those differ, and before
`work.readback_loaded`. It reads `verify_client`'s loaded set through `verify_client_checks_loaded` and pushes again
after a restart when the loaded set is missing or names another playbook hash. A restart with the same loaded set
pushes nothing, and a playbook with no local record pushes no such event. The packed event fits `pack_buf` (at most
`40 + 128 * 48` bytes).

When the active playbook has at least one control check record, `desk_ctl_control_checks_sync` pushes
`work.control_checks_loaded` right after `work.screen_checks_loaded`, or after the playbook's other events when
there is no screen check record, and before `work.readback_loaded`. It reads `verify_client`'s loaded control set
and pushes again after a restart when that set is missing or names another playbook hash. A restart with the same
loaded control set pushes nothing, and a playbook with no control record pushes no such event. The packed event
fits `pack_buf` (at most `40 + 64 * 112` bytes).

## Page plan and site description

A settings file may name a format 2 plan and the description of its site (`page_plan`, `page_site`).
`desk_ctl_pages_load` reads both with the same owner and mode checks as a playbook, checks the plan against the
description and compares both hashes with the settings line. Then `desk_ctl_pages_apply` pushes
`work.page_plan_loaded` when either hash differs from the loaded one. A run that is going on stops on that event.

A refusal pushes nothing. `settings_error_reason` is a word and a number and never quotes the file:
`bad_page_plan:<reason>` and `bad_page_site:<reason>` with `settings_error_line`, `page_plan_not_of_site:<reason>`,
`page_step_without_control:<step>`, `page_start_elsewhere:1`, `page_open_without_click:<step>`,
`page_left_after_typing:<step>`, `page_plan_hash_mismatch`, `page_site_hash_mismatch`, or `page_plan_without_reader`
when the worker has no `--reader-socket`.
The numbers are `deskplan_rc` and `desksite_rc`.

## Local screen check status

After a run has started, `desk_ctl_render_status` reads the active or last run counters through `verify_client`'s
selectors. It writes `local_checks_asked`, `local_checks_matched`, `local_checks_model` (fell back to the model),
and `local_checks_no`. All four lines are absent before any run. The `8192`-byte status bound reserves room for
their largest `uint32_t` values and the other fact lines; site blocks are omitted first and marked
`sites_truncated=true`. A crop blob refusal keeps its existing `settings_error_reason` line.

## Page run status

- `page_run_ending` stands only while a run that has ended waits for its keys and its button. It says whether the desk still asks for the
  release, or has asked three times without an answer: then every start is refused until a person has looked at the guest and restarted the worker.
- `run_yes` says what became of the last yes to a run: `not_used_yet`, `in_use`, `used` or `taken_back`. With it stand the way it came
  (`run_yes_way`), the number of the person, when it was given, when it ends, and the run that used it. No line stands before the first yes.

## Other responsibilities

`desk_ctl_apply_next_setting` pushes one differing setting event per call. `desk_ctl_render_status` and
`desk_ctl_maybe_write_status` write the status file at most once per `1000` ms. `desk_ctl_observe` notes refusal and
control outcomes for status. The spool processor in `apps/desk/ctl_spool` applies `work.site_cleared`,
`work.site_rested`, `work.site_enabled_set`, or `work.site_looking_set`.

## Limits and failure cases

Settings file `32768` bytes, lines `160` bytes, status file `8192` bytes, at most `192` crop blobs, `128` screen
check records and `64` control check records. Every stored count is bounds-checked before use. Unknown, malformed,
or unauthorized input changes nothing and is counted or refused in status.

## Tests

`tests/desk_ctl_club_stop_test.c` covers the lines `last_club_stop_utc` and `last_club_stop`.
`tests/desk_ctl_status_test.c` covers status facts, refusal windows, local screen check counts, the size bound
with largest values, site truncation, and old status lines.
`apps/desk/root/tests/desk_root_playbook_checks_test.c` covers crop blob loading and refusal, event order, restart,
old logs, and a playbook without local checks. `apps/desk/root/tests/desk_root_control_checks_test.c` covers control
check loading, locate records, restart, old logs, and the test site playbook.
