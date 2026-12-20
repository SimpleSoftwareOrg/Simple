# Desk system

The desk system (`systems/desk/system`, system number 8) drives a guest machine from outside over the
hypervisor monitor protocol.
It accepts only narrow posting intents and never runs code or agents inside the guest.

## Subsystems

- `guest` (scope 1, slot 1, `systems/desk/guest/catalog`, 32 entries):
  - `input` — pointer Bezier paths, UTF-8 typing, pacing, refused chords, caps.
  - `screen` — display size, frame capture lifecycle, 64-frame history ring, coordinate mapping.
  - `console_lock` — fail-closed lockout, probe silence timeout, rest countdown, landmark check gate.
  - `guest_gate` — fail-closed gate between `guest.input` and external `guest.driver_*` entries.
- `work` (scope 2, slot 2, `systems/desk/work/catalog`, 60 entries):
  - `run` — playbook run state machine, step walk, caps, bounded read-back wait, stops, restart to `unknown`.
  - `verify` — closed preview checks, single-use submit gate, prepare-only and dry-run, read-back.
  - `evidence` — per-run index of frames and verifier exchanges, retention sweep.
  - `site_rest` — per-site rest, person-needed items, UTC working hours, minimum run gap.
  - `club_calls` — MCP client for club `desk_claim`, `desk_report`, and `desk_renew` over `outcall.queue`.
  - `outcall.queue` — shared `lib/mod/outcall` queue driving HTTPS requests and blob-backed claim answers.

`guest_gate`, `screen`, `run`, `verify`, and `club_calls` start with `console_locked` / `locked` set to `1` in
`desk_system.c` so no driver input, capture, or claim leaves before `console_lock` emits `guest.console_unlocked`.
On restart (`EV_KIND_STARTED`), `console_lock` resets to held (`START`, 1) and emits `guest.console_locked` if unlocked.

## Routes and bridges

`lib/rt/evwire` forbids a module in `work` (scope 2) from emitting or non-wake handling entries in `guest`
(scope 1), forbids placing own-system entries in `foreign` (scope 15), and forbids self-routes.
Only fold-only slots cross subsystems directly inside `evstep`.
Command and reply events between `work` and `guest` therefore use appended `work.guest_*` mirror entries
(indices 31..38) declared as `desk_system` outlets and inputs, bridged by the host (or `desk_sys_kit` in tests).

| From | Entry | To | Path |
|---|---|---|---|
| `work.run`, `work.verify` | `work.guest_move_wanted` | `guest.input` (`guest.input_move_wanted`) | outlet -> bridge -> input |
| `work.run`, `work.verify` | `work.guest_click_wanted` | `guest.input` (`guest.input_click_wanted`) | outlet -> bridge -> input |
| `work.run`, `work.verify` | `work.guest_type_wanted` | `guest.input` (`guest.input_type_wanted`) | outlet -> bridge -> input |
| `work.run`, `work.verify` | `work.guest_key_wanted` | `guest.input` (`guest.input_key_wanted`) | outlet -> bridge -> input |
| `work.run`, `work.verify` | `work.guest_screen_wanted` | `guest.screen` (`guest.screen_wanted`) | outlet -> bridge -> input |
| `work.run` | `work.run_started` | `guest.input`, `guest.screen` (`guest.input_run_started`) | outlet -> bridge -> input |
| `guest.input` | `guest.input_pointer_move`, `button`, `key` | `guest.guest_gate` | internal to `guest` |
| `guest.guest_gate` | `guest.input_failed` | `guest.input` | internal to `guest` |
| `guest.input` | `guest.input_refused` | `work.run` (`work.guest_input_refused`) | outlet -> bridge -> input |
| `guest.screen` | `guest.screen_frame` | `work.evidence` | direct fold-only bind |
| `guest.screen` | `guest.screen_frame` | `work.run`, `work.verify` (`work.guest_screen_frame`) | outlet -> bridge -> input |
| `guest.screen` | `guest.screen_refused` | `work.run` (`work.guest_screen_refused`) | outlet -> bridge -> input |
| `guest.console_lock` | `guest.console_locked` | `guest.screen`, `guest.guest_gate` | direct in `guest` |
| `guest.console_lock` | `guest.console_locked` | `work.run`, `work.verify` (`work.guest_console_locked`) | outlet -> bridge -> input |
| `guest.console_lock` | `guest.console_unlocked` | `guest.screen`, `guest.guest_gate`, `work.run`, `work.verify` | direct / fold-only bind |
| `work.site_rest` | `work.site_start_allowed` | `work.run` | internal to `work` |
| `work.club_calls` | `work.run_wanted` | `work.site_rest` | direct in `work` |
| `work.club_calls` | `work.run_stop_wanted` | `work.run` | internal to `work` |
| `work.site_rest` | `work.site_start_refused` | `work.club_calls` | direct in `work` |
| `work.run` | `work.run_ended`, `work.rejected` | `work.club_calls` | direct in `work` |
| `work.club_calls` | `work.outcall_want` | `work.outcall.queue` | direct in `work` |
| `work.outcall.queue` | `work.outcall_go`, `work.outcall_done` | `work.club_calls` | direct in `work` |
| `work.club_calls` | `work.outcall_result` | `work.outcall.queue` | direct in `work` |
| `work.club_calls` | `work.outcall_request` | HTTPS driver | outlet |
| HTTPS driver | `work.outcall_answered`, `work.io_blob_stored` | `work.club_calls`, `work.outcall.queue` | input |
| clock driver | `work.clock_tick` | `work.club_calls`, `work.outcall.queue` | input |
| `work.club_calls`, `work.outcall.queue` | `work.clock_wake` | clock driver | outlet |
| `work.run` | `work.typed_content`, `work.typed_fields` | `work.verify` | internal to `work` |
| `work.verify` | `work.gate_opened`, `work.gate_refused`, `work.preview_ended` | `work.run` | direct in `work` |
| `work.run` | `work.run_ended` | `work.verify`, `work.evidence`, `work.site_rest` | direct in `work` |
| `work.verify` | `work.readback_ended` | `work.run`, `work.evidence`, `work.site_rest` | direct in `work` |
| `work.verify` | `work.readback_started` | `work.evidence` | direct in `work` |
| `work.run` | `work.step_started`, `work.step_ended` | `work.verify`, `work.evidence` | direct in `work` |
| clock driver | `work.tick` | `work.run`, `work.verify`, `work.evidence`, `work.site_rest` | input |
| clock driver | `guest.console_tick` | `guest.console_lock` | input |

## External ports

- Monitor driver (out): `guest.driver_pointer_move`, `guest.driver_button`, `guest.driver_key`,
  `guest.screen_wanted`.
- Monitor and blob drivers (in): `guest.input_sent`, `guest.input_failed`, `guest.screen_captured`,
  `guest.screen_failed`.
- Console probe (in): `guest.console_probed`, `guest.console_settings_set`, `guest.console_landmark_set`.
- Landmark verifier (out / in): `guest.console_landmark_wanted` / `guest.console_landmark_checked`.
- Verifier port (out / in): `work.verify_asked`, `work.preview_asked` / `work.verify_replied`
  (legacy `work.verify_answered` still folded), `work.verify_usage`.
- Blob sweep (out): `work.frame_removed`.
- Club job boundary and operator (in): `work.playbook_loaded`, `work.readback_loaded`,
  `work.step_classes_set`, `work.retention_set`, `work.site_rest_set`, `work.site_hours_set`,
  `work.run_wanted`, `work.typed_content`, `work.preview_fields`, `work.readback_address`,
  `work.site_cleared`, `work.readback_wait_set`, `work.club_config_set`.
- Club HTTPS driver and clock (in): `work.clock_tick`, `work.io_blob_stored`, `work.outcall_answered`.
- Club job boundary and operator (out): `guest.console_unlocked`, `guest.console_stop_requested`,
  `work.preview_ended`, `work.gate_opened`, `work.gate_refused`, `work.gate_result`, `work.run_ended`,
  `work.readback_started`, `work.readback_ended`, `work.person_needed`, `work.site_start_refused`,
  `work.site_clear_refused`, `work.run_stop_detail`, `work.rejected`, `work.outcall_request`,
  `work.clock_wake`, `work.club_job_claimed`, `work.club_report_queued`, `work.club_report_done`,
  `work.club_claim_done`.
- Internal only (not exposed at system border): `work.site_start_allowed`, `work.typed_fields`,
  `work.run_stop_wanted`.

`apps/desk` must never expose `guest.input_move_wanted`, `guest.input_click_wanted`, `guest.input_type_wanted`, or
`guest.input_key_wanted` directly; those inputs exist only for the `work` -> `guest` bridge.

## Known seams and not built yet

- No QMP driver package exists in `lib/drv/`; `systems/desk/system/tests/desk_sys_kit.c` is a scripted
  test kit that answers external entries directly rather than driving `lib/sim/qmpsim`.
- `guest.input` intentionally does not subscribe to `guest.console_locked` (pinned by
  `console_lock_integration_test`); `guest.guest_gate` enforces lockout at the driver border and
  `desk_property_lock_blocks_driver_until_unlock` checks no driver entry leaves until unlock and a
  passed landmark.
- Legacy `work.verify_answered` remains wired alongside `work.verify_replied` so older logs still fold;
  new callers should emit `work.verify_replied` with `question_kind`.
- `work.verify` suppresses missing-readback `work.readback_ended` emission on `work.step_ended` and
  `work.run_ended` to stay within the 32,768-byte static step budget and avoid an `evplan` cycle;
  restart (`EV_KIND_STARTED`) emits it if no read-back playbook was loaded.
- `work.site_rest` keys by `site_id` (little-endian in bytes 0..1 of `site_key`) because neither
  `lib/fmt/playbook` nor `docs/posting/playbooks.md` carries a site id in playbooks.
- Not built yet: `apps/desk` binary/tool/service, QMP driver, console probe driver, verifier outside
  call, approved field-content and media-slot path resolution, crop/`locate_control` lookup, `hash`/`crop`
  screen checks, `Shift+Tab` in `work_step`, and automatic playbook text conversion from `lib/fmt/playbook`.

## Design notes

- [docs/posting/desk.md](../../docs/posting/desk.md) — boundary, kiosk rules, stop rules, recovery.
- [docs/posting/playbooks.md](../../docs/posting/playbooks.md) — playbook format and closed contract.
- [docs/architecture.md](../../docs/architecture.md) — pure modules, selectors, append-only catalogs.
