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
  approved for the "N of M approved" view count, but a scheduled post is never held: its time came from a person or from
  the batch.
- A new text of a post whose older text is online (`posting_content_is_beside_live`) counts like a
  scheduled post in every state: it blocks nothing, is not held, releases no batch and gets no due second. `pub_follow` sends the edit
  on the approval. The answer to `approve` uses the same question. Without the edit right nothing is
  sent while the old post is online, so it holds up nothing either; once the old post is down the new text is a post like any other.
- An approved post of which a look once found a possible match (`posting_content_is_planned_by_hand`) is neither held nor planned, and not counted: while
  the match is open it could be online twice, and after the answer a person calls `schedule`. This ends when a later send of it was answered.
- When no blocking post remains, all approved posts of that channel and week are released together: each gets an
  `editorial.post_scheduled` whose due second comes from `rules_schedule_post` (quiet days, cadence order, lead
  time, slots), or else is the next free time: the first day from today to the event's day that is not quiet, has room
  under the daily limit, and whose preferred hour is not over. The channel's planned posts count for the limit. At most 16
  posts are scheduled per handler call; a `clock.wake` of one second continues the rest, and the release event comes last.
- Liveness: the deadline is `earliest_event_start_utc - lead_s` of that channel's cadence (lead 0 when no cadence
  is set). When the deadline is reached and blocking posts remain, posts approved before it are released with due time
  equal to the current second, if the event has not started, the day is not quiet and the daily limit has room. More than
  one hour after the deadline (`WEEK_BATCH_LATE_MAX_S`) they get the next free time instead. One
  `editorial.week_batch_released` event carries `total` and `left_out`: the blocking posts plus the approved posts that got
  no time. `posting_alerts` raises alert kind `week_batch_incomplete` with reason text "week batch released
  incomplete", the Monday local day, and the left-out and total counts.
- A post approved after the release gets the next free time. If there is none it stays approved and unplanned; it never
  goes out by itself, and the answer to the approval says so. There is no second alert.
- Switching the rule on never sends at once: approved posts get a time from the cadence. Posts whose event started more
  than a day ago (`WEEK_BATCH_LOOK_BACK_S`) are left alone. A planned post keeps its time when the rule changes.
- Each channel and week has its own deadline. One handler call releases one week; a wake of one second takes the next.
- A wait for a deadline or a planned time is at most 3,600 seconds (`CLOCKWAKE_DATA_MAX_S`), and at most 300 seconds
  (`EDITORIAL_SOON_WAIT_MAX_S`) while that time is no more than 3 hours away (`EDITORIAL_SOON_S`); the tick then waits
  again.
- A rule that is off behaves exactly as before: the module emits nothing for that channel.
- `week_batch_outlook_of` answers, without changing anything, what happens to an approved post: held (counts and latest
  time), planned (due time) or no free time. The posts of `week_batch_approvals` count as approved already.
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
`unapplied`. Without a cadence, or when no time is left, a post gets no due second and stays approved. The handlers need
scratch for one `rules_state`, in which planned posts are booked; without it, or with more than 256 bookings, nothing is
planned. `week_batch_state` is 16,400 bytes
(2,048 eight-byte records plus counters).

## Files

- `week_batch.h` — public types, capacities, query helpers, and module descriptor.
- `src/week_batch_internal.h` — internal evaluation and wake declarations.
- `src/week_batch_state.c` — initialization, folds, released record table, counters.
- `src/week_batch_view.c` — time conversion, group scans, held and count queries.
- `src/week_batch_eval.c` — release decision, scheduling, release event, wake arming.
- `src/week_batch_plan.c` — the due second of one post: deadline, cadence, next free time, daily limit.
- `src/week_batch_outlook.c` — the same plan as an answer for a person.
- `src/week_batch_on.c` — handlers for post, rule, and clock events.
- `src/week_batch_glue.c` — selector, fold thunks, reads (posts, rules, its own records, `posting.content`), module descriptor.
- `tests/` — release, boundary, liveness, outlook, capacity, state refusal, query refusal, handler refusal, and fuzz tests.
