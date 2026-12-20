# desk application

`apps/desk` binds `systems/desk` (`desk_system`) to its drivers, its own raw event file (`events.raw`),
its own blob store, and its own secrets store.
Nothing links `apps/desk` or `lib/drv/guestmon` into `apps/club` or `apps/demo`.

## Packages

- `apps/desk/app`: composition root library (`desk_application`, bridge table, key/coordinate maps,
  driver shim for `guestmon` and `consolelock`, driver loop wiring, external input gate, replay).
- `apps/desk/root`: settings parser and validator, production POSIX world, `desk_worker` binary,
  and end-to-end tests on simulated twins (`qmpsim`, `simfs`, `simclock`, `simrng`).

## Bound components

| Desk port / concern | Bound driver or module | Notes |
|---|---|---|
| `work.guest_move_wanted` | `guest.input_move_wanted` | Bridge table (`desk_app_bridge_table`) |
| `work.guest_click_wanted` | `guest.input_click_wanted` | Bridge table (`desk_app_bridge_table`) |
| `work.guest_type_wanted` | `guest.input_type_wanted` | Bridge table (with tail) |
| `work.guest_key_wanted` | `guest.input_key_wanted` | Bridge table |
| `work.guest_screen_wanted` | `guest.screen_wanted` | Bridge table |
| `work.run_started` | `guest.input_run_started` | Bridge table (`run_id`, `site_id`) |
| `guest.input_refused` | `work.guest_input_refused` | Bridge table |
| `guest.screen_frame` | `work.guest_screen_frame` | Bridge table (also direct fold to `evidence`) |
| `guest.screen_refused` | `work.guest_screen_refused` | Bridge table |
| `guest.console_locked` | `work.guest_console_locked` | Bridge table; also cancels queued monitor work |
| `guest.driver_pointer_move` | `lib/drv/guestmon` (`pointer_move`) | Scaled `0..dim-1` to `0..32767` |
| `guest.driver_button` | `lib/drv/guestmon` (`button`) | Same codes `1..3` and `pressed` `0..1` |
| `guest.driver_key` | `lib/drv/guestmon` (`key`) | Closed key map; unmapped keys refused and counted |
| `guest.screen_wanted` | `lib/drv/guestmon` (`screendump`) | Only when `screen_is_capturing` and unlocked |
| `guestmon.done` / `shot_done` | `guest.input_sent` / `guest.screen_captured` | Supplies configured `display_width`, `display_height` |
| `guestmon.failed` | `guest.input_failed` / `guest.screen_failed` | Routed by active request kind |
| Console lock probe | `lib/drv/consolelock` | `HELD` (1) -> `PROBE_HELD`; errors `2..6` -> `UNKNOWN` |
| `work.clock_tick` / `work.clock_wake` | `lib/drv/clock` (loop slot 0) | Asked clock over `ports_clock_t` |
| `work.tick`, `guest.console_tick` | `desk_app` periodic clock adapter | Same `ports_clock_t`, once per second |
| `work.outcall_request` / `answered` | `lib/drv/https` | Auth injected by secret name via `lib/drv/secrets` |
| `work.io_blob_stored` | `lib/drv/blobs` | Shared `stored_only` row for `https` and `guestmon` |
| `events.raw` | `lib/rt/evhost` / `lib/rt/evreplay` | Replayed before any driver runs |

## External ports and secret names

- Never reachable from outside the application: `guest.input_move_wanted`, `guest.input_click_wanted`,
  `guest.input_type_wanted`, `guest.input_key_wanted`, all other bridge target inputs, and driver-only reply inputs.
- External verifier port (no client built yet): `work.verify_asked`, `work.preview_asked`, and
  `guest.console_landmark_wanted` remain external entries. Unanswered `verify_asked` and `preview_asked`
  expire after `verifier_timeout_s` (default 5 s) and inject `WORK_VERIFY_UNAVAILABLE` (7), failing closed.
  Unanswered `guest.console_landmark_wanted` stays locked forever.
- Secret names: exactly two (`DESK_CLUB_TOKEN` and `DESK_VERIFIER_KEY` by default, configurable via
  settings and required to be distinct). No site credential exists anywhere in `apps/desk`.

## Desk keys with no `guestmon` key

| Desk key | Code | Action |
|---|---|---|
| `GUEST_KEY_NONE` | `0` | Refused before driver, counted in `unmapped_keys` |
| `GUEST_KEY_F1` .. `GUEST_KEY_F12` | `58` .. `69` | Refused before driver, counted in `unmapped_keys` |
| `GUEST_KEY_SUPER` | `73` | Refused before driver, counted in `unmapped_keys` |

Divergent codes mapped by `desk_app_key_map`: `BACKSPACE` (`51->52`), `ESCAPE` (`52->51`),
`SHIFT` (`70->62`), `CTRL` (`71->63`), `ALT` (`72->64`).
`guestmon` keys `58..61` (`HOME`, `END`, `PAGE_UP`, `PAGE_DOWN`) have no `GUEST_KEY_*` code.

## Seams worked around inside `apps/desk`

All eleven seams remain in the current `systems/desk` base (moving a pointer no longer uses `work.guest_click_wanted`).

1. `guestmon` and `consolelock` push via `drv_inlet_push` to an `evhost`, using `lib/mod/guestmon/catalog`
   and `lib/mod/consolelock/catalog` entries not present in `desk_system`. `desk_shim.c` provides an
   in-process RAM-backed `evhost` inbox validated against those locked library entries with zero file growth.
   System change: expose those driver entries or bind `guestmon` and `consolelock` directly in `desk_system`.
2. `guest.screen_wanted` is delivered as an outlet even when `guest.screen` (`screen_on_wanted`) emits
   `guest.screen_refused`. `desk_app` checks `screen_is_capturing` and lock state before dispatching
   `guestmon.screendump`. System change: emit a separate driver capture request entry only when accepted.
3. `work.tick` and `guest.console_tick` do not match `clock_tick_entry`, so `lib/drv/clock` binds only
   `work.clock_tick` / `work.clock_wake`; `desk_app_step_clock` drives `work.tick`, `guest.console_tick`,
   and `consolelock.probe` from the same `ports_clock_t`. System change: adopt `clock_tick_entry` and
   `clock_wake_entry` in `work.run`, `work.verify`, and `guest.console_lock`.
4. `work.run` (`run_on_tick`) times out unanswered step questions as `WORK_STOP_CAP_REACHED` (4 -> `"io"`)
   rather than `WORK_STOP_VERIFIER_UNAVAILABLE` (6 -> `"model_bad_reply"`), and `work.verify` (`verify_on_tick`)
   has no tick timeout for `work.preview_asked`. `desk_app` runs a bounded wait (`verifier_timeout_s`) and
   emits `work.verify_replied` with `WORK_VERIFY_UNAVAILABLE` (7), failing closed. System change: enforce
   verifier reply deadlines in `work.run` and `work.verify`.
5. `desk_system` has no input for `guestmon.up`, `guestmon.down`, or `guestmon.vm_event`; `desk_app` records
   them in counters and state. An active request fails via `guestmon.failed` (`guest.input_failed` or
   `guest.screen_failed`) and stops the run; a closed socket never causes a repeated command. System change:
   declare monitor lifecycle inputs in `guest` catalog and handle them in `desk_system`.
6. `systems/desk/work/run` (`run_emit_type_step`) emits `text_ref` (field names like `"title"`) instead of
   approved post text in `work.guest_type_wanted` because playbook content binding is not built yet.
   System change: resolve approved post fields (and upload media paths) before emitting `work.guest_type_wanted`.
7. `systems/desk/system` sets `outcall_initial.blobs.system = 8` (`DESK_SYSTEM_NUMBER`) while `desk_application`
   places `desk_system` at index 0 (system number 1), so `outcall.blobs.by_outcome` counters do not match
   `blobs_put` events. System change: let the application supply `outcall.blobs.system`.
8. `outcall.request` (`lib/mod/outcall/catalog`) has no custom header slot for `MCP-Protocol-Version`,
   `Mcp-Method`, or `Mcp-Name`. System change: add custom headers to `outcall.request` and `lib/drv/https`.
9. `systems/desk/guest/console_lock` locks on `EV_KIND_STARTED` (`guest.console_locked` bridged to
   `work.guest_console_locked`), and `systems/desk/work/verify` (`verify_on_console_locked`) ends read-back
   as `work.readback_ended` with `WORK_RB_RES_UNKNOWN` (2) and `WORK_STOP_PERSON_AT_CONSOLE` (5), so a crash
   between submit and read-back stops without a second submit and reports `unknown` until cleared.
   System change: defer or resume read-back after unlock and landmark check.
10. `systems/desk/work/club_calls` (`club_calls_glue.c`) folds `guest.console_unlocked` with no handler in
    `club_calls_handlers` emitting `clock.wake`, so `drvclock` never ticks `work.clock_tick` after unlock.
    `desk_app` sets `club_wake_needed` on `guest.console_unlocked` and emits one `work.clock_tick` on the
    next second if `drvclock_due` is zero. System change: handle `guest.console_unlocked` and emit `clock.wake`.
11. `systems/desk/work/run` (`run_on_tick`) emits `work.guest_screen_wanted` on the first `work.tick` while
    `step_phase == WORK_PHASE_ACT`, even if `guest.input` is still typing multi-key text; end-to-end tests
    step at 10 ms per monitor exchange so text steps finish before the 1 s tick. System change: wait for
    input completion before advancing from `WORK_PHASE_ACT` to `WORK_PHASE_CAPTURE`.

## Not built yet

- Verifier client (HTTP/local model) and automatic landmark checker.
- Operator control tool / CLI status command for `apps/desk`.
- Guest VM start/stop lifecycle management.
- Automatic playbook text conversion and post-content field binding in `systems/desk`.
