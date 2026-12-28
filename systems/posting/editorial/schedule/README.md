# editorial.schedule

Pure state and wake module for `systems/posting` subsystem `editorial` (scope 1).
It holds no writable static data, performs no I/O, reads no clock, and uses no local time.
All due times and tick comparisons are in UTC seconds (`int64_t`).

Design sources: [docs/posting/records.md](../../../../docs/posting/records.md) and
[lib/mod/clock/catalog/README.md](../../../../lib/mod/clock/catalog/README.md).

## Public interface

| Function | Purpose |
|---|---|
| `schedule_init` | Clears caller-owned `schedule_state` and sets the missed limit to 21,600 s (6 hours). |
| `schedule_set_missed_limit` | Sets the missed limit in seconds (bounded to 60..604,800 s). |
| `schedule_missed_limit` | Returns the active missed limit (defaults to 21,600 s if unset or out of range). |
| `schedule_fold` | Folds one stored `editorial.*` event into `schedule_state`. |
| `schedule_fold_tick` | Folds a `clock.tick` and its UTC step time, ignoring `INT64_MIN`. |
| `schedule_fold_wake` | Tracks pending relative wake seconds via `clockwake_fold`. |
| `schedule_channel_mode` and the fold of a channel | The mode is the one that counts (`shared/posting_channel_mode`): a channel is back at API only when its setting and its descriptor both say so. A channel that goes from by hand or desk back to API keeps back every waiting post whose time has come (`SCHEDULE_KEPT_BACK`): the next tick reports it as missed. A new time before that tick counts, also for a post that was handed over once and then missed: it goes out once at the new time. |
| `schedule_mark_missed` | Marks a reported missed post so subsequent ticks skip it. |
| `schedule_request` | Checks scheduling or rescheduling an approved post and returns the wanted wake. |
| `schedule_tick_with` | `schedule_on_tick` with the tables it reads: the content of the posts and the posts. |
| `schedule_on_tick` | Emits up to 16 `editorial.pub_due` facts, reports up to 16 missed posts, and returns the next wake. |
| `schedule_planned_at` | The place in the log of the approval or of the time, whichever came last. |
| `schedule_day_turned_quiet` | Says whether a local day became quiet for the channel after the post got its time. |
| `schedule_choice_all_days_quiet` | Says whether every day left before the event of a post is a quiet day for its channel (`schedule_choice.h`). |
| `schedule_find` | Looks up a post entry by `post_id`. |
| `schedule_due_utc` | Returns the UTC due second for a waiting scheduled post. |
| `schedule_earliest_due` | Returns the earliest UTC due second among waiting scheduled posts. |
| `schedule_want_wake` | Returns the single outstanding wake desire, if any. |
| `schedule_more_waiting` | Reports whether additional due or missed posts await the next tick. |
| `schedule_scheduled_count` | Counts scheduled posts neither fired nor marked missed. |
| `schedule_fired_count` | Counts distinct `pub_id` keys recorded from `editorial.pub_due`. |
| `schedule_missed_count` | Counts posts marked missed via `schedule_mark_missed`. |
| `schedule_unapplied_count` | Counts invalid or refused records ignored during folds. |
| `schedule_has_fired` | Reports whether a `pub_id` key already has an `editorial.pub_due`. |
| `schedule_channel_mode` | Returns the mode that counts for the channel (API until `channel_set` or `channel_desc` says something else). |

`schedule_module` exposes selector `editorial.schedule` folding `editorial.post_approved`, `editorial.post_scheduled`,
`editorial.post_stale`, `editorial.post_withdrawn`, `editorial.post_rejected`, `editorial.pub_due`, `editorial.pub_live`,
`editorial.channel_set`, `editorial.channel_desc`, `editorial.post_missed`, `editorial.missed_limit_set`,
`clock.tick`, and `clock.wake`. It reads `editorial.schedule`, `editorial.posts`, `editorial.publications`,
`posting.content` and `editorial.rules`, and handles:

| Request | Emits |
|---|---|
| `editorial.schedule_checked` | `editorial.post_scheduled` (and `clock.wake` after 1 second) or `editorial.rejected` (via `schedule_request`) |
| `editorial.pub_failed` | `editorial.post_missed` when the post was handed over, never left the server and is past the missed limit now (`schedule_find_refused_late`) |
| `clock.tick` | up to 16 `editorial.pub_due`, up to 16 `editorial.post_missed`, and `clock.wake` (via `schedule_on_tick`) |

Handler scratch holds `schedule_tick_result` via `ev_scratch`.

## Behaviour and wake rules

- `schedule` refuses while something of the post is or may be online, or no message row is free, and says which (`held_words`). A post
  that was held back gets no time by itself afterwards: a person calls `schedule`, or approves a new text.
- `editorial.post_approved` registers `(post_id, revision)` as eligible to be scheduled; later revisions replace older
  revisions while older fired `pub_id` keys remain recorded.
- `editorial.post_scheduled` stores the UTC due second only when the matching revision is `approved`, or already
  `scheduled` with the same channel (reschedule); a post that was handed over only when it is marked missed, and then it goes
  out once more. `schedule_request` refuses `worker` actors and unapproved posts.
- `editorial.pub_live` for the planned text ends its plan: the post is online, also when a person put it there after it was missed or
  kept back, so neither its time nor a new `schedule` sends it once more.
- `editorial.post_stale`, `editorial.post_withdrawn`, and `editorial.post_rejected` close the matching revision so it
  never becomes due.
- On `schedule_on_tick`, waiting scheduled posts with `due_utc <= now_utc` are ordered by `(due_utc, post_id)`.
  - Posts whose age is at most `missed_limit_s` become `editorial.pub_due` facts with `pub_id` computed by
    `publications_key` and `mode` from channel state (defaulting to `EDITORIAL_MODE_API`).
  - A post that goes nowhere (`posting_content_goes_nowhere`) is not handed over: it stays planned, `schedule` looks again after
    `CLOCKWAKE_UNKNOWN_S` at the latest, and it is handed over once when its destination is set within the limit. It takes no place in the
    batch of 16, so it holds back no other post. When its event has begun it counts as missed at once.
  - A post whose day became quiet after it got its time is not handed over either (`schedule_day_turned_quiet`): the place in the log of the
    time (`planned_at`) is compared with the one of the quiet day, for the planned day and for today. It waits for a new time, for a
    withdrawal, or for the day to be free again. A time given after the day became quiet was chosen on purpose and goes out.
    A post that was handed over before the day became quiet is not looked at again here.
  - Posts whose age exceeds `missed_limit_s` are NOT sent; they are returned in `result->missed`.
  - Ticks with `head->time_us == INT64_MIN` (unsynced wall clock) are ignored.
- At most 16 `editorial.pub_due` facts (and 16 missed items) are returned per tick. When more remain, `more_waiting`
  is set and the returned wake asks for "now" (`immediate = 1`, `after_s = 1`).
- The weekly batch does not hold a scheduled post: it holds approved posts, which have no due second. A scheduled post got
  its time from a person or from the batch, and goes out then.
- At most one wake is kept at a time. It holds the earliest UTC due time and sets `replaces = 1` when an active wake
  changes (such as an earlier due time arriving or the earliest post closing).
- Before any tick arrives (`has_tick == 0`), `wake.due_utc` carries the exact UTC second and `wake.after_s` is 0.
- Only a tick knows the time. Every accepted request asks for a tick after 1 second, because the last tick can be as old
  as the quiet time before the request; that tick then asks for the exact wait. `wake.after_s` in a request's result and in
  the state outside a tick counts from the last tick, and nothing is asked for by it.
- A tick asks for the earliest due second, but for 3,600 seconds at most (`CLOCKWAKE_DATA_MAX_S`), and for 300 seconds at
  most (`EDITORIAL_SOON_WAIT_MAX_S`) while that second is no more than 3 hours away (`EDITORIAL_SOON_S`) by the clock of
  the moment. A clock that was up to two hours slow and is set right lets a due post leave within 5 minutes. A day with one
  post, planned 12 hours ahead, costs 47 ticks. No tick is asked for when no post waits.
- Every `clock.tick` clears the pending wake `wake_s`, also one without a time. A request after a tick is never held back by
  a wake that is already spent.
- With a known time a post becomes `editorial.pub_due` within 2 seconds of its due second, never before it, however long
  the module was quiet and after a restart (`schedule_ontime_test`).
- After a restart (re-folding the log from empty state), any `pub_id` already present as `editorial.pub_due` in the
  log never fires again, even if `editorial.pub_due` is folded before `editorial.post_scheduled`.

## Which time a post gets

`schedule_choice_make` (`schedule_choice.h`) accepts a time from now up to and including the event's start, on a day that is not quiet and has
room. Refusals (`POSTING_WHEN_*` of `posting_when`): unreadable `at`; no known time, zone or rhythm; an hour that does not
exist or comes twice on a clock-change day (both choices named as `due_utc`, earlier first); a time that is over or after the
start; a quiet day; a full day; no time left in the rhythm; more than 256 posts (`RULES_SCHEDULED_MAX`) between today and the
event's day. A refusal also gives the nearest time that works, at the rhythm's hour or, without a rhythm, the asked hour.
A post without an event has no start to keep: it may go at any later time, and its days are counted up to a year ahead or up to
the asked day. Only the form without a time still counts back from the post's own time and is refused after it.
`schedule_choice_refuses_utc` is the one rule for a time given in UTC: after the event's start it gives the same refusal.
`schedule_choice_may_plan` says whether the post may be planned at all, and `schedule_choice_is_open` whether its plan may still change.
`schedule_choice_is_closed` says that `schedule` has to refuse it, and `schedule_choice_closed_way` whether it was sent or nobody knows.

`rules_state` knows only slots set by hand. `src/schedule_days.c` copies it into the caller's room and adds, for the days from
today to the event's day, the channel's scheduled posts and its publications, and the same event's posts on other channels for
the channel order. The post itself, failed publications and posts that missed their time do not count. A scheduled post and
its publication have the same key and count once. Before `day_in_span` works out a publication's local day, `book_sent` leaves
out a publication whose UTC day is more than two days before or after the span, and falls through to `day_in_span` near the ends of
`int64_t`; every search is bounded by `PUBLICATIONS_CAP` (4,096).

Its tests are `tests/schedule_choice_local_test.c`, `..._rhythm_test.c`, `..._full_test.c`, `..._words_test.c` and
`..._fuzz.c`: the chosen time, both clock changes, the daily limit, every sentence, and that an accepted time is never past
or after the start.

## Limits and failure cases

- Posts capacity: `SCHEDULE_POSTS_CAP` is 2,048 (`EDITORIAL_REJECTED_FULL`).
- Fired keys capacity: `SCHEDULE_FIRED_CAP` is 4,096 (matches `PUBLICATIONS_CAP`).
- Batch limit per tick: `SCHEDULE_DUE_BATCH_MAX` is 16.
- Missed limit (rule in `systems/posting/shared/posting_missed`): default 21,600 s (6 hours), allowed range 60 s (1 minute) to 604,800 s (7 days).
- Age subtraction uses unsigned two's-complement difference after checking `due_utc <= now_utc`, so `INT64_MIN` and
  `INT64_MAX` cannot overflow.
- Invalid stored events (non-zero reserved bytes, out-of-range scalars, mismatched tail lengths, wrong `pub_id`, or
  invalid transitions) are ignored and increment `unapplied` (saturating at `UINT32_MAX`).
- Selectors clamp stored `post_count` and `fired_count` to their capacities.

## Catalog note

- `editorial.post_missed` and `editorial.missed_limit_set` are now in `systems/posting/editorial/catalog`, along with
  the `clock` library (`clock.tick`, `clock.wake`).
- `schedule_on_clock_tick` emits `editorial.post_missed` for overdue posts so missed outcomes are durable across
  restarts, and `schedule` folds `editorial.missed_limit_set` to configure the missed window.

## State size

- `schedule_entry`: 32 bytes.
- `schedule_channel`: 8 bytes.
- `schedule_wake`: 24 bytes.
- `schedule_state`: 172,232 bytes (zero implicit padding, fits `EV_MAX_STATE_BYTES`).
