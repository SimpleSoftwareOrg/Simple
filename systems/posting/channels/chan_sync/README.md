# channels.sync

Pure channel reactor module for `systems/posting` subsystem `channels` (scope 2).
It turns due API publications (`editorial.pub_due` with `mode = 1`) into `outcall.want` calls,
enforces one publication in flight per channel, holds back sends while a channel's switch is off,
classifies `outcall.done` outcomes per [docs/posting/publish.md](../../../../docs/posting/publish.md),
runs token refresh exchanges after unauthorized answers when the channel codec asks for it,
and handles restarts with calls in flight according to each channel's `outcome_class`.

| Part | Content |
|---|---|
| module | `channels.sync`; descriptor `chan_sync_module` |
| selector | `channels.sync` (`chan_sync_book`, 9,624 bytes) |
| slots | 0 `editorial.pub_due`, 1 `editorial.channel_desc`, 2 `editorial.channel_set` |
| handles | `clock.tick`, `outcall.done`, `rt.started`, `channels.switch_set`, slots 0..2 |
| emits | `channels.started`, `channels.ended`, `channels.check_wanted`, `channels.check_result`, `channels.alert`, `outcall.want`, `clock.wake` |
| scratch | `CHAN_SYNC_SCRATCH_BYTES` (16,384 bytes) for wake computation |

The module is pure: no allocation, no writable static data, no I/O, and no calls into other modules.
It never compares channel names or channel numbers; it reads `mode`, `outcome_class`, `service`, `enabled`,
and `flags` from folded `editorial.channel_desc` records. Manual (`mode = 2`) and desk (`mode = 3`) publications
are ignored and counted in `ignored`.

Because subsystem `channels` may not depend on `editorial` module code, `chan_sync` emits `channels.ended`,
`channels.check_wanted`, `channels.check_result`, and `channels.alert`. When the composition root is built,
`editorial.publications` turns those entries into `editorial.pub_*` facts.

## Behaviour

- **Cutover switch:** every channel starts with `switch_on = 0` (off). While off, no `SEND` or `PUBLISH_STEP`
  leaves for that channel; due publications wait and `chan_sync_waiting` reports `switch_off` and `CHAN_WAIT_SWITCH_OFF`.
- **One in flight per channel:** on each `clock.tick` of known time, each usable idle channel starts at most one
  call (`outcall.want` with `attempts_max = 1`). Multiple idle channels start in the same tick.
- **Outcomes:**
  - `OK`: `channels.ended(LIVE)` with `remote_id` tail (or `CONTAINER_READY` for step 1 of a `TWO_STEP` channel,
    saving the container id up to 31 bytes for step 2).
  - `UNREACHABLE` / `TIMEOUT` with `DONE_FLAG_NOT_SENT` and non-5xx status: `RETRY` (`retryable = 1`),
    backoff 60 s doubling to 900 s.
  - `LIMITED` with `attempts = 0`: `QUEUE_BUSY` (`retryable = 1`, wait 5 s); stays due and does not count as failure.
  - `LIMITED` with `attempts > 0`: `RATE_LIMITED` (`retryable = 0`), channel hold `max(retry_after_s, 360)` clamped
    to 3,600 s; stays due.
  - `REFUSED` / `TOO_LARGE`: `CONTENT_REFUSED` (`retryable = 0`); never repeated.
  - `UNAUTHORIZED` / `NOT_CONFIGURED`: `AUTH_REFUSED` (`retryable = 0`); halts only that channel and emits
    `channels.alert` (`stopped = 1`). A codec that can refresh also sets `done_arg.flags`
    `CHANNELS_DONE_FLAG_REFRESH` (8) on its unauthorized answer (`gbp` on HTTP 401, not 403).
  - **Token refresh:** when an unauthorized answer carries `CHANNELS_DONE_FLAG_REFRESH`, the channel has not
    spent its current refresh (`refresh_used = 0`), and at least `CHAN_SYNC_REFRESH_FLOOR_S` (600) seconds of
    stored entry-head time have passed since the last refresh started, the channel halts, the answered call ends
    `UNKNOWN` (`BAD_ANSWER`, so a send is never repeated), and the channel marks `refresh_pending`. The next
    `clock.tick` emits one `channels.started` and `outcall.want` with `operation = CHANNELS_OP_TOKEN_REFRESH`
    (5) through `outcall.queue`; the refresh item has a zero `pub_id`, so `publications` ignores its events.
    Starting the refresh sets `refresh_used = 1`, clears `refresh_pending`, and records the tick entry's head time
    as `last_refresh_utc`.
    - Refresh answer `OK` with `CAPTURED`: `channels.ended(REFRESHED)` clears the halt; due never-sent
      publications go out on later ticks. `refresh_used` stays 1 until a later non-refresh API call on that
      channel is answered as authorized.
    - **Re-arming:** the first non-refresh call answered as authorized clears `refresh_used`, so a later
      unauthorized answer may refresh once more. Authorized answers are: `LIVE` or `CONTAINER_READY` (success),
      `RATE_LIMITED` (far-side 429, not local `QUEUE_BUSY`), and `CONTENT_REFUSED` with non-zero HTTP status
      (far-side 4xx such as 400, 404 or 422, or a 2xx rejected post; local pre-call refusals have status 0).
      `UNAUTHORIZED`, `NOT_CONFIGURED`, transport not-sent retries, unknown/lost/bad answers, and local pre-call
      refusals do not re-arm.
    - **Still no loop:** a second unauthorized answer before any authorized answer sees `refresh_used = 1`, so the
      channel halts with one `channels.alert(AUTH_EXPIRED, stopped = 1)` and sends no second refresh until a
      person switches the channel on again.
    - **Refresh floor:** at most one refresh starts per channel in any 600 seconds of stored entry-head time.
      A refresh wanted earlier than 600 seconds after the last refresh start halts as above, emits one
      `channels.alert(AUTH_EXPIRED, stopped = 1)`, and sends no refresh. The floor is read from stored folds only
      (`channels.started` and unauthorized `channels.ended` head times), so replay and restart decide the same;
      a person switch clears the halt and `refresh_used`, not the floor timestamp.
    - Refresh not captured, HTTP 400, bad answer, or timeout: the channel stays halted, one
      `channels.alert(AUTH_EXPIRED, stopped = 1)` is emitted, and nothing is retried.
    - Restart (`rt.started`) with the refresh in flight: clears the refresh item, keeps the halt and
      `refresh_used = 1`, emits one `channels.alert(AUTH_EXPIRED, stopped = 1)`, and sends no second refresh.
      Restart before the refresh tick keeps `refresh_pending` and asks once on the next tick. Restart after a
      captured refresh and before the first authorized answer keeps `refresh_used = 1` and the cleared halt.
  - `UNKNOWN` / `LOST` / `BAD_ANSWER` / exchanged timeout / 5xx / ambiguous flags: `UNKNOWN` (`retryable = 0`).
- **Repeated failure:** 5 consecutive failures on a channel halt that channel and emit
  `channels.alert(REPEATED_FAILURE, stopped = 1)`. Any success resets the streak.
- **Unknown and restart:** on `rt.started` with a call in flight, the call becomes `UNKNOWN` (`RESTART`).
  - For `listing` (`outcome_class = 1`): read-only `CHECK` calls run first at 60, 120, 240, 480, and 900 s
    (even if the publish switch is off, so rollback resolves unknowns safely).
    `PRESENT` ends live (or advances step 1 to step 2); only `ABSENT` allows a repeat; exhausting 5 checks emits
    `channels.alert(UNKNOWN_GAVE_UP, stopped = 0)`.
  - For `record_only` (2) and `neither` (3): nothing is ever repeated and `channels.alert(UNKNOWN_GAVE_UP)` fires.
  - Two-step channels track `step` (1 container, 2 publish) separately so a step-2 restart checks step 2 only.

## Selectors

- `chan_sync_channel_of`: descriptor and runtime state for channel 1..16 (`NULL` out of range).
- `chan_sync_switch_is_on`: whether the cutover switch is on.
- `chan_sync_in_flight`: currently active item for a channel (`NULL` when idle).
- `chan_sync_last_success`: timestamp (UTC seconds) of the last successful call.
- `chan_sync_last_success_remote`: far-side id bytes of the last successful call (0 and NULL when none; a success
  without an id clears it, up to 128 bytes).
- `chan_sync_last_failure`: timestamp, status, result, outcall outcome, and failure streak of the last failure.
- `chan_sync_waiting`: counts of waiting items (`switch_off`, `halted`, `disabled`, `busy`, `rate_limited`,
  `checking`, `ready`) and primary wait reason.
- `chan_sync_need` / `chan_sync_need_view`: `clockwake_probe` wake calculation.

## Limits and failure cases

| Limit | Value | Past the limit |
|---|---:|---|
| Channels | 16 | ignored / `NULL` / empty info |
| Waiting queue | 64 items | `dropped` increments; no overwrite |
| Check attempts | 5 | `channels.alert(UNKNOWN_GAVE_UP)` |
| Check/retry backoff | 60..900 s | capped at 900 s |
| Rate-limit hold | 360..3,600 s | clamped to 3,600 s |
| Repeated-failure stop | 5 consecutive | halts channel + `channels.alert` |
| Refreshes without an authorized answer between | 1 | halts channel + `channels.alert`, no second refresh |
| Refresh floor per channel | 600 s between refresh starts | earlier refresh wanted halts + `channels.alert` |
| Refresh exchanges in flight per channel | 1 | next refresh waits on the same halt |
| Step-1 container id | 31 bytes | treated as `UNKNOWN` (`BAD_ANSWER`) |

## Files

| File | Content |
|---|---|
| `chan_sync.h` | constants, state structs, module descriptor, public selectors |
| `src/chan_sync_glue.h`, `src/chan_sync_glue.c` | `ev_module`, slot definitions, thunks, emits |
| `src/chan_sync_rules.c` | backoff, timer math, channel/item lookup |
| `src/chan_sync_classify.c` | generic `outcall.done` classification |
| `src/chan_sync_fold.c`, `src/chan_sync_fold_misc.c` | event folds with bounds checks |
| `src/chan_sync_tick.c`, `src/chan_sync_done.c`, `src/chan_sync_start.c` | event handlers |
| `src/chan_sync_need.c` | wake probe and scratch helpers |
| `src/chan_sync_select.c` | public selectors |
| `tests/chan_sync_bench.h`, `tests/chan_sync_bench.c` | `evtest_kit` bench |
| `tests/chan_sync_*_test.c` | flow, outcome, restart, refresh, re-arm, and selector tests |
| `tests/chan_sync_refresh_test.c` | refresh request, capture, re-arm, loop bound, 10-minute floor, restart, replay |
| `tests/chan_sync_rearm_test.c` | answer classes that clear or keep `refresh_used` |
| `tests/chan_sync_fuzz.c` | fuzz target folding extreme stored records and refresh answers first |
