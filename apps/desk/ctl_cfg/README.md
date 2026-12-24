# apps/desk/ctl_cfg: desk control configuration parsing and playbook conversion

Pure C parsers and converters for the desk control settings. No allocation, no I/O, no writable static data.

## Playbook conversion

`desk_pb_convert_file` parses a playbook, fills `work_playbook_loaded` and its `work_step` records, then calls
`desk_pb_fill_screen_checks`, `desk_pb_fill_control_checks` and `desk_pb_fill_crop_blobs`. The playbook header and
step records are unchanged.

A playbook of which no step checks the landmark is refused (`no step checks landmark: <screen>`): the check of a locked
console takes its records and its question from the first step that waits for the landmark or asks `session_alive`
(`verify_client_rules_landmark_scan_playbook`, the same function the running desk uses). When that step looks at another
screen, the playbook is refused (`landmark check looks at: <screen>`): the console would open on that screen's picture,
or never.

`desk_pb_landmark_way` says how the landmark is answered: `none` (no playbook), `picture`, or that only a model can
answer because the landmark has no `hash` and no `crop` check.

`desk_pb_fill_screen_checks` fills `desk_ctl_parsed.screen_checks_hdr` (playbook hash and `record_count`) and
`screen_checks` with at most 128 `work_screen_check` records in ascending (`step_index`, `kind`) order. Each step
contributes its screen's present `hash` and `crop` checks, hash before crop. A `wait` step uses its target screen
(`arg_index`); other steps use `screen_index`. The landmark screen gets its records like any other: from them
`work.verify_client` opens a locked console without a model. Read-back entries are separate
and get no records. A playbook with no local screen check gets `record_count` 0. Crop records carry `tol_pct` and
`delta`; hash records carry 0 for both.

`desk_pb_fill_control_checks` fills `desk_ctl_parsed.control_checks_hdr` (playbook hash and `record_count`) and
`control_checks` with at most 64 `work_control_check` records in ascending `step_index` order. Each `move` step
contributes one record when its control has a crop or the `locate_control` fallback; `click` steps and controls
with neither get none. Each `move` step with a record also gets `WORK_STEP_FLAG_LOCATE` in
`desk_ctl_parsed.playbook_steps`; no other step gets it. The record copies the region, crop fields and fallback.
The label is carried with length 1..64 only with a `locate_control` fallback; otherwise its length and bytes are
zero. A playbook with no matching `move` step gets `record_count` 0.

`desk_pb_fill_crop_blobs` fills `desk_ctl_parsed.crop_blobs` with each distinct crop blob hash named by a control
crop reference and a screen `crop` check, in first-seen playbook order (controls, then screens), at most 192
entries. The length of each entry is `width * height * 3` of its rectangle. The same hash with two different
lengths refuses the playbook with reason `crop_blob_size_conflict` at the line of the second use.

## Page plan lines

`page_plan FILE SHA256HEX` and `page_site FILE SHA256HEX` name a format 2 plan and its site's description. Each stands
at most once (`bad_page_ref`), and one without the other is refused (`page_plan_without_its_pair`).

## Failure cases and limits

`desk_ctl_parse_err.reason` carries a short fixed reason text and `line` the 1-based playbook line. Playbook files
are at most 32,768 bytes, lines at most 160 bytes, steps at most 64, screens at most 64, controls at most 64, and
crop blobs at most 192 entries. Every stored value is bounds-checked before use as an index, size or count.
