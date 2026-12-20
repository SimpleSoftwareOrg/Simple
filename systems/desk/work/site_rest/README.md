# desk work site_rest module

Pure event-sourced module that decides, per site, whether a desk run may start now.
Holds no writable static data, performs no I/O, reads no clock, and calls no other module.

## Site key

The `work.run_wanted` and `work.run_started` entries carry a 16-bit `site_id` (playbooks carry no site id).
`site_rest_site_key(site_id, out)` encodes `site_id` in little-endian bytes `0..1` of a zero-padded
32-byte `site_key` so two playbooks of one site share one rest and block.
This module maps `run_id` to `site_key` by folding `work.run_started` in a 64-entry ring buffer
(plus the active run slot).

## Stop classification

`work.run_ended.stop_reason` is locked to `0..7` in `work.lock`.
`WORK_STOP_UNEXPECTED_SCREEN` (2) is the stop reason `run` emits for blockers, warnings, unexpected screens, and
refusals (`WORK_QID_NO_BLOCKER`, `WORK_QID_SCREEN_MATCHES`, and guest refusals); it applies `warning_rest_s`.
All other stops for a person (`WORK_RESULT_STOPPED`, `WORK_RESULT_WAITS_PERSON`, or `WORK_NEXT_PERSON`) apply
`other_rest_s` (default 0: only the person's clear matters).
`work.readback_ended` with `next_action == WORK_NEXT_PERSON` (2) follows the same rule.

## Behaviour

- **Settings:**
  - `work.site_rest_set` sets `warning_rest_s`, `other_rest_s`, and `run_gap_s` atomically.
    Out-of-bounds updates are ignored.
  - `work.site_hours_set` sets UTC working hours (`start_min_utc`, `end_min_utc` in `0..1439`, `enabled` in `0..1`).
    Default is disabled (always open).
    When enabled and `start == end`, all 24 hours are open.
    When `start < end`, open is `[start, end)`.
    When `start > end`, the window wraps across midnight (`>= start || < end`).
    Local time zones are outside this module.
- **Person-needed items:**
  - Each stop for a person emits one `work.person_needed` carrying `site_key`, `stop_reason`, `run_id`, and
    `rest_until_us`.
    It never carries a credential, token, password, or code.
  - A second stop for the same site and stop reason while the first item is open emits nothing.
    The fold still extends `rest_until_us` monotonically when a newer warning runs longer.
- **Clearing:**
  - `work.site_cleared` closes matching open items for `site_key` (`stop_reason == 0` closes all open items on the
    site; `1..7` closes that reason).
  - Clearing never removes or shortens an active rest deadline.
    Both the clear and rest expiration must hold before a run may start.
  - Invalid clears emit `work.site_clear_refused` with a pinned reason code:
    `WORK_CLEAR_REFUSE_UNKNOWN_SITE` (1), `WORK_CLEAR_REFUSE_NOTHING_OPEN` (2),
    `WORK_CLEAR_REFUSE_BAD_PERSON` (3), `WORK_CLEAR_REFUSE_BAD_REASON` (4).
- **Start decision and handler shape:**
  - `site_rest_may_start(state, site_key, now_us)` checks, in order:
    1. Open person-needed item (`WORK_START_WAITS_PERSON`, 1)
    2. Active rest deadline (`WORK_START_RESTING`, 2)
    3. Another site active (`WORK_START_OTHER_ACTIVE`, 5)
    4. Minimum gap since last run end (`WORK_START_TOO_SOON`, 4)
    5. Outside UTC working hours (`WORK_START_OUTSIDE_HOURS`, 3)
    6. Otherwise allowed (`WORK_START_ALLOWED`, 0)
  - The `work.run_wanted` handler emits `work.site_start_refused` with the same decision fields when refused
    and internal `work.site_start_allowed` when allowed so `work.run` starts only allowed runs.
  - `work.readback_ended` skips emitting `work.person_needed` while `run_id` is still active because
    `work.run` emits `work.run_ended` and `site_rest_on_run_ended` emits the single `work.person_needed`.
- **Restart and replay:**
  Folding the stored log again restores identical state and produces the exact same decisions.

## Limits and eviction

| Item | Default | Bounds / cap |
|---|---|---|
| Sites in state | — | 32 (`SITE_REST_MAX_SITES`) |
| Open person-needed items | — | 256 (`SITE_REST_MAX_ITEMS`) |
| Tracked run ids | — | 64 (`SITE_REST_MAX_RUNS`) |
| Warning rest (`warning_rest_s`) | 86,400 s (24 h) | 3,600..2,592,000 s (1 h..30 d) |
| Other person-stop rest (`other_rest_s`) | 0 s | 0..2,592,000 s (0..30 d) |
| Minimum run gap (`run_gap_s`) | 1,800 s (30 min) | 0..86,400 s (0..24 h) |
| Working hours (UTC) | disabled (always) | `0..1439` |

Past 32 sites, the oldest site (smallest `order_rank`) that waits for nothing (not active, no open item, and not
resting at the current event time) is evicted first.
If all 32 sites are active, waiting for a person, or resting, the new site entry is dropped rather than evicting a
live block or rest.

## Selectors

`site_rest_site_key`, `site_rest_may_start`, `site_rest_get_site`, `site_rest_list_open` (oldest first), `site_rest_open_count`,
`site_rest_site_count`, `site_rest_warning_rest_s`, `site_rest_other_rest_s`, `site_rest_run_gap_s`,
`site_rest_hours_enabled`, `site_rest_work_start_min`, `site_rest_work_end_min`, `site_rest_is_warning_stop`.
