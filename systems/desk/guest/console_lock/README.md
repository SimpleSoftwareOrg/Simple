# desk guest console_lock module

Pure event-sourced module that owns console lockout state for `systems/desk/guest`.
It does no I/O, reads no clock, holds no writable static data, and calls no other module.

## Behaviour

- **Start is held:** Before any probe arrives, `console_lock_work_allowed` is false with reason `START` (1).
- **Probe observations:** `guest.console_probed` carries `probe_time_us` and `status` (`HELD` 1, `FREE` 2, `UNKNOWN` 3).
  `UNKNOWN` and any unexpected status value count as held (fail closed).
- **Silence timeout:** Missing probes longer than `probe_limit_ticks` (default 10, bounds 2..600) count as held.
  At `probe_limit_ticks` ticks the probe is still fresh; at `probe_limit_ticks + 1` ticks it times out.
- **Lock emission:** On `HELD`, `UNKNOWN`, or silence timeout, `guest.console_locked` is emitted once per locked episode.
  Repeated held, unknown, or timed-out events do not emit `guest.console_locked` again.
- **Rest period:** On transition from held, unknown, or timed out to `FREE`, a rest countdown starts
  (`rest_ticks`, default 30, bounds 0..3600). No landmark check is requested until rest reaches zero.
  The first tick after the free probe counts as one second regardless of `missed`, so idle time before the
  probe does not shorten the rest; later ticks count `1 + missed` as before.
- **Landmark check gate:** Once `FREE` and rest reaches zero, the module emits `guest.console_landmark_wanted` for each
  configured site (up to 32 sites set by `guest.console_landmark_set`), carrying `check_id`, `playbook_hash`,
  `landmark_code`, and `site_id`.
  With zero configured sites, the console stays locked with reason `NO_LANDMARK` (6) and does not unlock.
- **Taking a landmark back:** `guest.console_landmark_set` with a `playbook_hash` of 32 zero bytes removes that site and
  puts every other one back to not checked; an open check of that site no longer counts. An unlocked console is locked
  by it. A site that is not there changes nothing. A build that does not know this keeps the site with a playbook that
  does not exist: its console stays locked until a landmark is set for the site again.
- **Unlock:** Only after every configured site returns `guest.console_landmark_checked` with matching `check_id`,
  matching `site_id`, and `passed == 1` while the probe is still `FREE` and fresh does the module emit
  `guest.console_unlocked`.
- **Failed landmark:** Any non-passed result (`passed != 1`) keeps the console locked with reason `SIGNIN` (8) and emits
  `guest.console_stop_requested` with `reason = GUEST_STOP_SIGNIN` (1, "a person is needed: sign in") once.
- **Settings:** `guest.console_settings_set` updates `probe_limit_ticks` and `rest_ticks` when both are in bounds;
  out-of-range settings are ignored.
- **Counters and selectors:** `console_lock_get_status` returns `connect_count`, `held_ticks`, `last_change_time_us`,
  `last_landmark`, `work_allowed`, and `lock_reason`.
- **Idempotence and restart:** All state folds from stored events; on `EV_KIND_STARTED` the console counts as held
  with reason `START` (1) until the first fresh `FREE` probe and passed landmark check.
  If the console was unlocked before restart, `guest.console_locked` is emitted once; if already locked, nothing
  extra is emitted.

## Lock reasons

`NONE` (0), `START` (1), `HELD` (2), `UNKNOWN` (3), `PROBE_TIMEOUT` (4), `REST` (5), `NO_LANDMARK` (6),
`LANDMARK_PENDING` (7), `SIGNIN` (8).

## Limits

- Configured sites: 32 (`CONSOLE_SITES_MAX`). Sites beyond 32 are ignored.
- Probe limit: default 10 ticks, bounds 2..600 ticks.
- Rest period: default 30 ticks, bounds 0..3600 ticks.
- `last_landmark`: `NONE` (0), `PASSED` (1), `FAILED` (2).
