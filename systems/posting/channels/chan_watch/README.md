# channels.watch

Pure watch module for `systems/posting` subsystem `channels` (scope 2).
It checks live publications on channels that can be asked by listing (`outcome_class = 1`),
confirms that they stay visible, marks them `gone` after two clean absent answers in a row,
and records `rejected_after` when the far side reports post-publication rejection.
It never posts, edits, or deletes anything: every `outcall.want` it emits carries `CHANNELS_OP_CHECK` (4).

| Part | Content |
|---|---|
| module | `channels.watch`; descriptor `chan_watch_module` |
| selector | `channels.watch` (`chan_watch_book`, 336,168 bytes) |
| slots | 0 `editorial.pub_live`, 1 `editorial.pub_failed`, 2 `editorial.post_withdrawn`, 3 `editorial.pub_due`, 4 `editorial.channel_desc`, 5 `editorial.channel_set` |
| handles | `clock.tick`, `outcall.done`, `rt.started`, `channels.watch_config`, `channels.watch_until_set`, `channels.started`, `channels.ended`, slots 0..5 |
| emits | `channels.watch_started`, `outcall.want` (`CHECK` only), `channels.confirmed`, `channels.gone`, `channels.rejected_after`, `channels.alert`, `clock.wake` |
| scratch | `CHAN_WATCH_SCRATCH_BYTES` (344,064 bytes) |

The module is pure: no allocation, no writable static data, no I/O, and no calls into other modules but
the reader `chan_whose`. It reads `channels.watch`, `posting.content` (only the start of the event) and `channels.sync`.
It reads `channels.sync` only to know whether a channel is halted or switched off before the list; otherwise it folds `channels.started` and `channels.ended` to avoid starting a check
while the channel reactor has a call in flight. The reactor's call is over at its `outcall.done` (same call number, an
operation of a channel), at its `channels.ended`, or at a restart: a look after a lost send whose answer is unclear has no `channels.ended`,
and every call gets an `outcall.done`, also one that is never answered (`LOST`).
It uses `channels.watch_started` (with `operation` locked to 4) and call numbers from `1073741825` upward
so watch checks never collide with `chan_sync`'s `channels.started` or call numbering.

## Schedule and call counts

All three watch settings come from `channels.watch_config` (defaults apply until set):

| Setting | Default | Bounds | Meaning |
|---|---:|---:|---|
| `first_delay_s` | 600 s (10 min) | 60..86,400 s | delay before the first check after going live |
| `repeat_s` | 21,600 s (6 h) | 300..604,800 s | repeat interval after each confirmation |
| `watch_days` | 14 days | 1..90 days | default watch span when no end time slot is set |

`channels.watch_until_set` overrides the watch end time for one publication when supplied by the composition root.
At most 1 watch check is in flight per channel, none while the reactor has one, and at most 8 checks start per tick.

Steady-state calls per day per channel with default 6-hour repeats (4 checks per publication per day):

| Watched publications | Steady-state calls/day | Average calls/hour | Day-1 peak if all go live at hour 0 |
|---:|---:|---:|---:|
| 10 | 40 | 1.67 | 50 |
| 50 | 200 | 8.33 | 250 |
| 200 | 800 | 33.33 | 1,000 |

Each publication gets about `1 + 14 * 4 = 57` checks over a default 14-day watch span.

## Outcomes and recovery

- **Which answer:** a look is found by the number of its call and its operation, as in `channels.sync`. A descriptor that names another
  service while the look is out does not lose the answer, so a post that is gone is still told.
- **What is asked:** the call carries the first 31 bytes of the id that the send's answer gave. The Google codec asks for that one
  post by its name; Facebook and Instagram compare the ids in their list of the 10 newest posts, so an older post is "unsure".
- **Found (`CHANNELS_CHECK_PRESENT`):** marks the publication `confirmed` with the check time, resets `absent_count`
  and `error_count`, updates `remote_id` if present, emits `channels.confirmed`, and schedules the next check in `repeat_s`.
- **Rejected after (`CHANNELS_CHECK_REJECTED_AFTER`):** marks `rejected_after`, emits `channels.rejected_after`
  and one `channels.alert` (`CHANNELS_ALERT_REJECTED_AFTER`, `stopped = 0`), and stops checking.
- **Clean absent (`CHANNELS_CHECK_ABSENT`):**
  - 1st consecutive absent: keeps state unchanged, sets `absent_count = 1`, retries after `first_delay_s`.
  - 2nd consecutive absent: marks `gone`, emits `channels.gone` and one `channels.alert` (`CHANNELS_ALERT_POST_GONE`,
    `stopped = 0`), and stops checking. Never reposts automatically.
  - 2nd consecutive absent that is a 404 for that one post: no `gone` yet. A 404 alone is not certain, the key may no
    longer reach the place. One list of the place is asked first (a call without an id), on the normal queue and limits.
    A whole list without the post gives `gone` with `absent_count = 3` (`CHANNELS_GONE_CERTAIN_CHECKS`): the service has
    no such post. A list with the post confirms it and the count starts again. A list that fails or is cut off gives
    `gone` with `absent_count = 2`, as a miss in a list does; it is not asked again. A channel that is halted or switched
    off in `channels.sync` when the list is due gets no call and the same `gone` with 2. A busy queue or a restart keeps
    the list owed.
- **Unsure (`CHANNELS_CHECK_UNSURE`) or error:** preserves state, clears `absent_count`; retries with 60 s doubling
  backoff capped at 900 s.
- **Not seen online in time:** one `channels.alert` (`CHANNELS_ALERT_NOT_SEEN`, with the `pub_id`, `stopped = 0`) for a post that no
  look has found yet. It comes with an answered look that is `UNSURE`, at least one hour after the post went live, when its event
  starts in less than 24 hours or 48 hours have passed. It comes once per post (`unseen_told`), never after a look has found the
  post, and never on a channel without looks. A look without an answer does not raise it: that is `LOOK_FAILED`. The looks go on.
- **No answer 96 times in a row (`CHAN_WATCH_BLIND_LOOKS`, about a day):** one `channels.alert` (`CHANNELS_ALERT_LOOK_FAILED`,
  no `pub_id`, `stopped = 0`) for the channel, not one per post; the looks go on. Only failed calls count: any answer of the far
  side, also `UNSURE`, starts the count again, and a rate limit or a busy queue neither counts nor clears it.
- **No token (`UNAUTHORIZED`, `NOT_CONFIGURED`) on a service that fetches its token:** the watch only tries again after 60 s;
  `channels.sync` sees the same answer and fetches the token in between.
- **Rate limited (`OUTCALL_OUTCOME_LIMITED`, `attempts > 0`):** holds the channel for `max(retry_after_s, 360)` clamped
  to 3,600 s without changing state or `absent_count`.
- **Queue busy (`OUTCALL_OUTCOME_LIMITED`, `attempts = 0`):** waits 5 s on the item without changing state or `absent_count`.
- **Restart (`rt.started`) with a check in flight:** clears `flying` and `reactor_flying`; nothing becomes `gone` and the
  check is asked again at the next eligible slot.
- **Failed or withdrawn:** `editorial.pub_failed` and `editorial.post_withdrawn` (linked via `editorial.pub_due`)
  stop watching and remove the entry.
  A withdrawal ends the watch of every revision up to the withdrawn one, so also of a live post that has a newer draft; one
  for an older revision changes nothing. A rejected draft is no withdrawal: the live post stays online and watched.
  A post that goes live only after its withdrawal (its lost answer is settled late) is not watched either: Simple deletes it
  itself or a person does, so its absence is no news.
- **Another number from a person:** when an `editorial.pub_live` of a person brings a number for a newer revision, an older revision of the
  same post on the same channel with a different number is no longer watched: that number was mistyped, and it would be reported as gone.

## Unwatched channels

Channels whose `outcome_class` is not `1` (`listing`) — or that are manual, desk, disabled, or lack a descriptor —
are never called. Both sides count, `editorial.channel_set` and `editorial.channel_desc`, not the one that came last: the channel is at
the API only when neither says by hand or desk (`shared/posting_channel_mode`). Their live
publications are stored in the unwatched list (reason = `outcome_class`, or `255` if no
descriptor has arrived yet). If a later `editorial.channel_desc` marks the channel watchable (`listing`, API, enabled),
entries waiting with reason `255` move into the watch table.

## Selectors

- `chan_watch_policy_of`: active `first_delay_s`, `repeat_s`, and `watch_days`.
- `chan_watch_of_pub`: per-publication state (`unwatched`, `waiting`, `confirmed`, `gone`, `rejected_after`), timestamps,
  `absent_count`, `next_check_s`, `until_utc`, `flying`, `alert_sent`, and `unwatched_reason`.
- `chan_watch_of_channel`: per-channel watchability, `outcome_class`, `reactor_flying`, `watch_flying`, `hold_s`, counts,
  and `next_check_s` (`UINT32_MAX` when nothing is scheduled).
- `chan_watch_unwatched_list`: lists unwatched live publications for one channel (`1..16`) or all channels (`0`) with reason.
- `chan_watch_need` / `chan_watch_need_view`: `clockwake_probe` wake calculation.

## Limits and failure cases

| Limit | Value | Past the limit |
|---|---:|---|
| Watched publications | 1,024 | oldest non-flying `confirmed` evicted first (`evicted`++); if none, new entry dropped (`dropped`++) |
| Unwatched publications | 1,024 | extra entries ignored |
| Link cache (`pub_id` -> `post_id` / `until`) | 1,024 | extra links ignored |
| Checks started per tick | 8 | remaining ready channels wait for next tick |
| Checks in flight per channel | 1 | none while reactor has a call in flight |
| Clean absents before `gone` | 2 | never on the first absent |
| Remote id stored | 128 B | `channels_call_arg.ref` carries up to 31 B |
| `first_delay_s` / `repeat_s` / `watch_days` | 60..86,400 / 300..604,800 / 1..90 | invalid config ignored |

## Files

| File | Content |
|---|---|
| `chan_watch.h` | constants, state structs, selector structs, module descriptor, public selectors |
| `src/chan_watch_glue.h`, `src/chan_watch_glue.c` | `ev_module`, slot definitions, thunks, emit helpers |
| `src/chan_watch_rules.c` | policy, watchability, timers, backoff, lookup, eviction |
| `src/chan_watch_fold.c`, `src/chan_watch_fold_call.c` | bounds-checked event folds |
| `src/chan_watch_tick.c`, `src/chan_watch_done.c` | tick, restart, config, and `outcall.done` handlers |
| `src/chan_watch_need.c` | `clockwake_probe` and scratch helpers |
| `src/chan_watch_select.c` | public selectors |
| `tests/chan_watch_bench.h`, `tests/chan_watch_bench.c` | `evtest_kit` bench |
| `tests/chan_watch_*_test.c` | schedule, outcome, safety, blind, unseen, list and capacity tests |
| `tests/chan_watch_audit_*_test.c` | refusal audit tests: policy, outcome, answer, channel, live, events, feedback, table, select |
| `tests/chan_watch_fuzz.c` | fuzz target folding extreme stored records first |
