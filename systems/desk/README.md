# Desk system

The desk system (`systems/desk/system`, default system number 8, rebindable via `desk_system_bind`) drives a
guest machine from outside over the hypervisor monitor protocol.
It accepts only narrow posting intents and never runs code or agents inside the guest.

## Subsystems

- `guest` (scope 1, slot 1, `systems/desk/guest/catalog`, 56 entries):
  - `input` — one-step pointer moves, UTF-8 typing at one pace, blob keys without text in events, refused chords, caps, `guest.input_done`.
  - `screen` — display size, frame capture lifecycle, 64-frame history ring, accepted `guest.driver_screen_wanted`.
  - `console_lock` — fail-closed lockout, probe silence timeout, rest countdown, landmark check gate, `clock.tick`/`wake`.
  - `guest_gate` — fail-closed gate between `guest.input` and external `guest.driver_*` entries (including `guest.driver_blob_key`).
  - `guest_launch` — helper building the validated QEMU guest argument list (`guest_launch_build`).
- `work` (scope 2, slot 2, `systems/desk/work/catalog`, 96 entries):
  - `run` — playbook run state machine, binds content field hashes/slices and media slot paths, waits for `input_done` before capture.
  - `page_run` — walks a format 2 plan (`lib/fmt/deskplan`) on a page the page reader sees. One question at a time, every
    answer the plan does not name is a stop, nothing is repeated. Only one of `run` and `page_run` is active, and a
    stop of either waits for a person before either starts again. So far it only looks whether the page of an
    `open` step shows; it does not bring the page up.
  - `landmark_check` — bridged console landmark check: captures the sentinel landmark frame while locked, asks
    `work.verify_asked` (`WORK_QKIND_LANDMARK`, `WORK_QID_SESSION_ALIVE`) with timeout, answers via
    `work.guest_landmark_checked`.
  - `verify` — closed preview checks with verifier deadline, single-use submit gate, prepare-only and dry-run,
    read-back deferred across restart while locked (bounded wait, never resubmits), `clock.tick`/`wake`.
  - `evidence` — per-run index of frames and verifier exchanges, retention sweep on `clock.tick`/`wake`.
  - `site_rest` — per-site warning rest (24 h base, doubling within 7 days up to 30 days), person rest and
    enable/disable switch, person-needed items, UTC working hours, minimum run gap.
  - `club_calls` — MCP client for club `desk_claim`, `desk_report`, and `desk_renew` over `outcall.queue`;
    stages `work.club_job_content`, reports `work.club_fail_detail` reasons, wakes on unlock and monitor up.
  - `content_bind` — fetches text/media blobs as `outcall` service `2` (`desk_blob`) and verifies JSON-RPC 2.0
    envelopes, refusals, hash and decoded length, validates that the key plan can type the text, emits
    `work.content_bound` and `work.media_stage_wanted`.
  - `outcall.queue` — shared `lib/mod/outcall` queue driving HTTPS requests and blob-backed claim answers.
  - `verify_client` — verifier client behind a two-function codec table (empty in the system), queues one
    `outcall.request_blobs` call per question on service `3`, parses answers with `verify_answer` and emits
    `work.verify_replied` and `work.verify_usage`; stores no reply, frame or field text bytes.
  - helpers — `run_rules`, `verify_answer`, `verify_question`, `catalog_bridge`, `catalog_club`, and shared `club_calls_parse` and `key_plan`
    hold stateless rules, parsers, builders, and bridge layouts.

`guest_gate`, `screen`, `run`, `verify`, and `club_calls` start with `console_locked` / `locked` set to `1` in
`desk_system.c`, and `club_calls` starts with `monitor_down` set to `1`, so no driver input, capture, or claim
leaves before `console_lock` emits `guest.console_unlocked` and the monitor reports `guest.monitor_up`.
On restart (`EV_KIND_STARTED`), `console_lock` resets to held (`START`, 1) and emits `guest.console_locked` if unlocked,
`screen` clears any in-flight capture and locks, `club_calls` sets `monitor_down = 1`, and `verify` defers an
unfinished read-back (`VERIFY_RB_DEFERRED`, 7) until unlock and landmark check pass.

## Routes and bridges

`lib/rt/evwire` forbids a module in `work` (scope 2) from emitting or non-wake handling entries in `guest`
(scope 1), forbids placing own-system entries in `foreign` (scope 15), and forbids self-routes.
Fold-only and wake-only binds may cross subsystems directly inside `evstep`.
Command and reply events between `work` and `guest` use `work.guest_*` mirror entries declared as `desk_system`
outlets and inputs, bridged by the host (or `desk_sys_kit` in tests).

| From | Entry | To | Path |
|---|---|---|---|
| `work.run`, `work.verify` | `work.guest_move_wanted` | `guest.input` (`guest.input_move_wanted`) | outlet -> bridge -> input |
| `work.run`, `work.verify` | `work.guest_click_wanted` | `guest.input` (`guest.input_click_wanted`) | outlet -> bridge -> input |
| `work.run`, `work.verify` | `work.guest_type_wanted` | `guest.input` (`guest.input_type_wanted`) | outlet -> bridge -> input |
| `work.run` | `work.guest_blob_type_wanted` | `guest.input` (`guest.input_blob_type_wanted`) | outlet -> bridge -> input |
| `work.run`, `work.verify` | `work.guest_key_wanted` | `guest.input` (`guest.input_key_wanted`) | outlet -> bridge -> input |
| `work.run`, `work.verify`, `work.landmark_check` | `work.guest_screen_wanted` | `guest.screen` (`guest.screen_wanted`) | outlet -> bridge -> input |
| `work.run` | `work.run_started` | `guest.input`, `guest.screen` (`guest.input_run_started`) | outlet -> bridge -> input |
| `work.run`, `work.page_run` | `work.run_ended`, `work.page_release_wanted` | `guest.input` (`guest.input_end_wanted`) | outlet -> bridge -> input |
| `guest.console_lock` | `guest.console_locked`, `guest.console_unlocked` | `guest.input` (ends what is under way) | internal to `guest` |
| `guest.input` | `guest.input_pointer_move`, `button`, `key` | `guest.guest_gate` | internal to `guest` |
| `guest.input` | `guest.input_done` | `work.run` (`work.guest_input_done`) | outlet -> bridge -> input |
| `guest.guest_gate` | `guest.input_failed` | `guest.input` | internal to `guest` |
| `guest.input` | `guest.input_refused` | `work.run` (`work.guest_input_refused`) | outlet -> bridge -> input |
| `guest.screen` | `guest.screen_frame` | `work.evidence` | direct fold-only bind |
| `guest.screen` | `guest.screen_frame` | `work.run`, `work.verify`, `work.landmark_check` (`work.guest_screen_frame`) | outlet -> bridge -> input |
| `guest.screen` | `guest.screen_refused` | `work.run`, `work.landmark_check` (`work.guest_screen_refused`) | outlet -> bridge -> input |
| `guest.console_lock` | `guest.console_locked` | `guest.screen`, `guest.guest_gate` | direct in `guest` |
| `guest.console_lock` | `guest.console_locked` | `work.run`, `work.verify`, `work.landmark_check` (`work.guest_console_locked`) | outlet -> bridge -> input |
| `guest.console_lock` | `guest.console_unlocked` | `guest.screen`, `guest.guest_gate`, `work.run`, `work.landmark_check` | direct / fold-only bind |
| `guest.console_lock` | `guest.console_unlocked` | `work.verify`, `work.club_calls` | wake-only cross-subsystem handle |
| `guest.console_lock` | `guest.console_landmark_wanted` | `work.landmark_check` (`work.guest_landmark_wanted`) | outlet -> bridge -> input |
| `work.landmark_check` | `work.guest_landmark_checked` | `guest.console_lock` (`guest.console_landmark_checked`) | outlet -> bridge -> input |
| monitor driver | `guest.monitor_up` | `work.run` (fold), `work.club_calls` (wake-only) | direct / wake-only bind |
| monitor driver | `guest.monitor_down` | `work.club_calls` (fold), `work.run` (`work.guest_monitor_down`) | fold / outlet -> bridge -> input |
| monitor driver | `guest.vm_event` | `work.run` (`work.guest_vm_event`) | outlet -> bridge -> input |
| `work.site_rest` | `work.site_start_allowed` | `work.run` | internal to `work` |
| `work.club_calls` | `work.club_job_content` | `work.content_bind` | direct in `work` |
| `work.content_bind` | `work.content_bound` | `work.run` (fold) | direct in `work` |
| `work.content_bind` | `work.club_fail_detail`, `work.content_failed` | `work.club_calls`, `work.run` (fold) | direct in `work` |
| `work.content_bind` | `work.media_stage_wanted` | app media adapter (`work.media_staged`) | outlet -> adapter -> input |
| `work.club_calls`, `work.content_bind` | `work.run_wanted` | `work.site_rest` | direct in `work` |
| `work.club_calls` | `work.run_stop_wanted` | `work.run` | internal to `work` |
| `work.site_rest` | `work.site_start_refused` | `work.club_calls` | direct in `work` |
| `work.run` | `work.run_ended`, `work.rejected` | `work.club_calls` | direct in `work` |
| `work.club_calls` | `work.outcall_want` | `work.outcall.queue` | direct in `work` |
| `work.outcall.queue` | `work.outcall_go`, `work.outcall_done` | `work.club_calls` | direct in `work` |
| `work.club_calls` | `work.outcall_result` | `work.outcall.queue` | direct in `work` |
| `work.club_calls`, `work.content_bind` | `work.outcall_request_headers` | HTTPS driver | outlet |
| HTTPS driver | `work.outcall_answered_headers`, `work.io_blob_stored` | `work.club_calls`, `work.outcall.queue` | input |
| clock driver | `work.clock_tick` | `work.run`, `work.verify`, `work.evidence`, `work.site_rest`, `work.club_calls`, `work.landmark_check` | input |
| clock driver | `work.clock_tick` | `work.outcall.queue` | input |
| `work` modules | `work.clock_wake` | clock driver | outlet |
| clock driver | `guest.clock_tick` | `guest.console_lock` | input |
| `guest.console_lock` | `guest.clock_wake` | clock driver | outlet |
| `work.run` | `work.typed_content`, `work.typed_fields` | `work.verify` | internal to `work` |
| `work.verify` | `work.gate_opened`, `work.gate_refused`, `work.preview_ended` | `work.run` | direct in `work` |
| `work.run` | `work.run_ended` | `work.verify`, `work.evidence`, `work.site_rest` | direct in `work` |
| `work.verify` | `work.readback_ended` | `work.run`, `work.evidence`, `work.site_rest` | direct in `work` |
| `work.verify` | `work.readback_started` | `work.evidence` | direct in `work` |
| `work.run` | `work.step_started`, `work.step_ended` | `work.verify`, `work.evidence` | direct in `work` |

Legacy `work.tick` and `guest.console_tick` remain wired and folded so older stored event logs fold to the same state.

## External ports

- Monitor driver (out): `guest.driver_pointer_move`, `guest.driver_button`, `guest.driver_key`,
  `guest.driver_screen_wanted` (emitted only when `guest.screen` accepts a capture).
- Monitor driver library entries (in and out): `guestmon.done`, `guestmon.shot_done`, `guestmon.failed`,
  `guestmon.up`, `guestmon.down`, `guestmon.vm_event`; requests `guestmon.pointer_move`, `guestmon.button`,
  `guestmon.key`, `guestmon.screendump`, `guestmon.release` are declared outlets.
- Monitor and blob inputs (in): `guest.input_sent`, `guest.input_failed`, `guest.screen_captured`,
  `guest.screen_failed`, `guest.monitor_up`, `guest.monitor_down`, `guest.vm_event`.
- Console driver library entries: `consolelock.locked` and `consolelock.unlocked` (in and out), and
  `consolelock.probe` (out); `guest.console_probed`, `guest.console_settings_set`, `guest.console_landmark_set`
  remain inputs.
- Landmark checker port (out / in): `work.guest_landmark_wanted` is fed by the bridge from
  `guest.console_landmark_wanted`; `guest.console_landmark_wanted` remains a system outlet and
  `guest.console_landmark_checked` remains a direct input bridged from `work.guest_landmark_checked`.
- Verifier port (out / in): `work.verify_asked`, `work.preview_asked` / `work.verify_replied`
  (legacy `work.verify_answered` still folded), `work.verify_usage`; `work.verify_client` consumes the
  questions internally through `outcall.queue` service `3` and emits the blob request pair
  `outcall.request_blobs` / `outcall.answered_blobs` (catalog entries 79 and 80).
  Landmark questions use `WORK_QKIND_LANDMARK` (4) and expire with a failed check answer.
  Unanswered step, preview, and read-back questions expire after `work.verify_timeout_set` (default 5 ticks, 1..60)
  with `WORK_STOP_VERIFIER_UNAVAILABLE` (6). A `WORK_VERIFY_REFUSED` (9) answer stops at once with
  `WORK_STOP_VERIFIER_REFUSED` (10), never retried, applies the site warning rest, and ends `unknown` after submit.
  The club report maps refusal to `WORK_CLUB_STOP_MODEL_BAD_REPLY` (10) and shows it as a bad reply until it has
  its own code.
- Blob sweep (out): `work.frame_removed`.
- Club job boundary and operator (in): `work.playbook_loaded`, `work.readback_loaded`,
  `work.step_classes_set`, `work.retention_set`, `work.site_rest_set`, `work.site_hours_set`,
  `work.run_wanted`, `work.typed_content`, `work.preview_fields`, `work.readback_address`,
  `work.site_cleared`, `work.site_enabled_set`, `work.site_rested`, `work.readback_wait_set`,
  `work.verify_timeout_set`, `work.club_config_set`.
- Club HTTPS driver and clocks (in): `work.clock_tick`, `guest.clock_tick`, `work.io_blob_stored`,
  `work.outcall_answered_headers`.
- Club job boundary and operator (out): `guest.console_unlocked`, `guest.console_stop_requested`,
  `work.preview_ended`, `work.gate_opened`, `work.gate_refused`, `work.gate_result`, `work.run_ended`,
  `work.readback_started`, `work.readback_ended`, `work.person_needed`, `work.site_start_refused`,
  `work.site_clear_refused`, `work.run_stop_detail`, `work.rejected`, `work.outcall_request_headers`,
  `work.clock_wake`, `guest.clock_wake`, `work.club_job_claimed`, `work.club_report_queued`,
  `work.club_report_done`, `work.club_claim_done`.
- Internal only (not exposed at system border): `work.site_start_allowed`, `work.typed_fields`,
  `work.run_stop_wanted`.

`apps/desk` must never expose `guest.input_move_wanted`, `guest.input_click_wanted`, `guest.input_type_wanted`, or
`guest.input_key_wanted` directly; those inputs exist only for the `work` -> `guest` bridge.

## Known seams and not built yet

- `lib/drv/guestmon` drives QMP over `lib/io/qmp`; `systems/desk/system/tests/desk_sys_kit.c` is the scripted
  system test kit that answers external entries directly rather than driving `lib/sim/qmpsim`.
- `guest.input` intentionally does not subscribe to `guest.console_locked` (pinned by
  `console_lock_integration_test`); `guest.guest_gate` enforces lockout at the driver border and
  `desk_property_lock_blocks_driver_until_unlock` checks no driver entry leaves until unlock and a
  passed landmark.
- Legacy `work.verify_answered`, `work.tick`, and `guest.console_tick` remain wired so older logs still fold.
- `work.verify` suppresses missing-readback `work.readback_ended` emission on `work.step_ended` and
  `work.run_ended` to stay within the static step budget and avoid an `evplan` cycle;
  restart (`EV_KIND_STARTED`) emits it if no read-back playbook was loaded.
- `work.site_rest` keys by `site_id` (little-endian in bytes 0..1 of `site_key`) because neither
  `lib/fmt/playbook` nor `docs/posting/playbooks.md` carries a site id in playbooks.
- A disabled site's `work.run_wanted` is refused with `WORK_START_DISABLED` before a run starts; the club claim
  itself is site-agnostic, so a job already claimed for a disabled site is reported stopped, not run.
- Verifier codec: `work.verify_client` is registered with an empty codec slot; no production codec or app
  binding exists until a real verifier service is chosen.
- `hash`/`crop` screen checks are linked: `apps/desk/app` binds `lib/drv/framecheck` at driver 3 and links
  `lib/fmt/inflate`, `lib/fmt/pngrows`, and `lib/fmt/pixcheck` through it; `systems/desk/system` links
  `systems/desk/work/verify_client` with `systems/desk/work/screen_rules`; `framecheck.wanted`,
  `framecheck.done`, and `work.screen_checks_loaded` are bound in `systems/desk/work/catalog`. Not linked:
  control crop lookup on `move`, `locate_control`, and local checks on the landmark and read-back screens;
  landmark and read-back questions still use the model path.
- Not built yet: control crop lookup on `move`, `locate_control` fallback, local checks on the landmark and
  read-back screens, a production verifier codec/service, the guest VM start/stop lifecycle, a club-side image
  answer for `desk_blob`, and images above `1048576` bytes in `lib/drv/blobs`.

## Design notes

- [docs/posting/desk.md](../../docs/posting/desk.md) — boundary, kiosk rules, stop rules, recovery.
- [docs/posting/playbooks.md](../../docs/posting/playbooks.md) — playbook format and closed contract.
- [docs/architecture.md](../../docs/architecture.md) — pure modules, selectors, append-only catalogs.
