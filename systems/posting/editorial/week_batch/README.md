# editorial.week_batch

Pure module for `systems/posting` subsystem `editorial` that holds approved posts of one channel for one local
calendar week until every blocking post of that week is approved or withdrawn, then releases them together or at
the lead-time limit. All state lives in caller-owned `week_batch_state`; there is no allocation, no writable static
data, no I/O, and no clock read.

## Week and batch rules

- A week starts Monday 00:00 and ends Sunday 24:00 in the venue time zone from `editorial.rules` (`rules_zone_set`).
  `rules_week_day` converts a UTC second to that Monday's local day number, so a daylight-saving change inside a
  week does not split or merge a batch.
- `editorial.rule_week_batch_set` sets or clears the rule per channel (`channel` 1..16, `enabled` 0 or 1). Enabling
  requires a valid zone; removing is always allowed. Each channel's rule is pinned in `rules_state.week_batch`.
- While the rule is on for a channel, an approved post in week `W` is held when the same channel has at least one
  post in week `W` still in `draft` or `stale`. Withdrawn and rejected posts do not block. `scheduled` counts as
  approved for the "N of M approved" view count.
- When no blocking post remains, all approved posts of that channel and week are released together: each gets an
  `editorial.post_scheduled` whose due second comes from `rules_schedule_post` (quiet days, cadence order, lead
  time, slots). At most 16 posts are scheduled per handler call; a `clock.wake` of one second continues the rest.
- Liveness: the deadline is `earliest_event_start_utc - lead_s` of that channel's cadence (lead 0 when no cadence
  is set). When the deadline is reached and blocking posts remain, approved posts are released with due time equal
  to the current second and one `editorial.week_batch_released` event carries `left_out = blocking count` and
  `total`. `posting_alerts` raises alert kind `week_batch_incomplete` with reason text "week batch released
  incomplete", the Monday local day, and the left-out and total counts. Posts approved later in the same week
  schedule immediately without a second alert.
- A rule that is off behaves exactly as before: the module emits nothing for that channel.
- `week_batch_post_held` answers the view with `approved` and `total` counts for a held approved post and the
  reason text is rendered by `posting_view` as `held for the week's batch: N of M approved`.

## Limits and failure cases

| Resource | Limit | Past the limit |
|---|---:|---|
| Released batch records | 2,048 (`WEEK_BATCH_CAP`) | release event ignored, `unapplied` incremented |
| Scheduled emits per call | 16 (`WEEK_BATCH_EMIT_MAX`) | `clock.wake` after one second |
| Posts scanned per group | `POSTS_CAP` 2,048 | stored `count` clamped |
| Week day | 0..84,005 (`EDITORIAL_RULE_DAY_MAX`) | stored release event ignored |
| Channel | 1..16 | stored release event ignored |
| Total and left-out | total 1..2,048, left-out 0..2,048, left-out <= total | stored release event ignored |

Invalid stored release events (wrong length, reserved bytes, out-of-range values) and unknown fold kinds increment
`unapplied`. If `rules_schedule_post` refuses a release due to missing cadence or too-late time, the due second
falls back to the current second so the batch still goes out. `week_batch_state` is 16,400 bytes
(2,048 eight-byte records plus counters).

## Files

- `week_batch.h` — public types, capacities, query helpers, and module descriptor.
- `src/week_batch_internal.h` — internal evaluation and wake declarations.
- `src/week_batch_state.c` — initialization, folds, released record table, counters.
- `src/week_batch_view.c` — time conversion, group scans, held and count queries.
- `src/week_batch_eval.c` — release decision, scheduling, release event, wake arming.
- `src/week_batch_on.c` — handlers for post, rule, and clock events.
- `src/week_batch_glue.c` — selector, fold thunks, reads, module descriptor.
- `tests/` — release, boundary, liveness, capacity, state refusal, query refusal, handler refusal, and fuzz tests.
