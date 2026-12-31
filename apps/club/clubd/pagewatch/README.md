# `pagewatch`: did anything that a page shows change since mark N?

Pure club module answering whether a page seen by a person at mark `since` is
`CLUBD_PAGEWATCH_SAME`, `CLUBD_PAGEWATCH_CHANGED`, or `CLUBD_PAGEWATCH_GONE`.
Nothing here is wired into root or `lib/drv`.

## Tables derived from declarations

At `clubd_pagewatch_init` (and after a screenbook change, `off_bits` change, log
rollback, or running application exchange):

- **Event kind to selectors**: walked from `host->plan` (`evplan_kind.folds` and
  `evplan_ref.selector`) across every system and scope. Each `(system, selector)`
  gets a flat index `system_first_selector[system] + selector`.
- **Page to selectors**: walked from `plan->pages` (`clubd_plan_document`,
  `clubd_plan_texts`, `screenfile_glance_at`, `face_states_of`, `clubd_page_home`,
  and `evplan_selector_named`). Every page also watches `venue.people`,
  `people.owners`, and `screenbook.book`.
- **Page flags**: `CLUBD_PAGEWATCH_OUTSIDE_SYSTEM` (`face_is_system`),
  `CLUBD_PAGEWATCH_OUTSIDE_KEYS` (`face_is_keys`), and
  `CLUBD_PAGEWATCH_TIME_MINUTE` when a block text references
  `wait_hours_count`, `wait_minutes_count`, or `silent_minutes_count`; all other
  pages advance on the 07:00 club day (`words_shown_day`).
- **Room**: fixed capacities inside `clubd_pagewatch`, held by `_Static_assert`
  and runtime checks. Any overflow leaves the watcher unsure so queries return
  `CLUBD_PAGEWATCH_CHANGED` (never `CLUBD_PAGEWATCH_SAME` by mistake).

## Updates and queries

- `clubd_pagewatch_note(watch, system, kind, seq)`: O(selectors folded by kind)
  for each newly stored event. Updates `selector_touched[s]` and `page_touched[p]`
  using a monotonic 64-bit mark `(start_epoch << 32) | local_version`.
- `clubd_pagewatch_sync(watch, world)`: catches up from `evhost` via
  `evhost_next_seq` and `evhost_scan` without editing `lib/rt/evhost`, detects
  restarts, gaps, rollbacks, and `evhost_swap`, rebuilds when declarations or
  screens change, and refreshes `clubd_page_system_mark`, `clubd_page_store_mark`,
  `off_bits`/`press_bits`, and `now_utc`.
- `clubd_pagewatch_state(watch, ask)`: `const` O(1) idle check with no scan or
  allocation. Ignores layout query parameters, returns `CHANGED` for `?try=`,
  `GONE` for unknown/closed/invalid-date pages or revoked rights, and `CHANGED`
  whenever any check cannot be sure.

## Known limits

- `evhost_scan` always starts at `RAWFILE_HEADER_BYTES`, so catch-up via
  `evhost_scan` is O(log size) per call when new events exist; wiring into a
  driver should prefer `evfollow` or feeding `clubd_pagewatch_note` per commit.
- Time-of-day transitions between 07:00 boundaries on non-minute pages
  (`start_utc`/`end_utc`/`due_utc`/`pause_ends_at`) are not scheduled in v1.
