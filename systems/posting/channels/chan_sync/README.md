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
| selector | `channels.sync` (`chan_sync_book`, 35,872 bytes) |
| slots | 0 `editorial.pub_due`, 1 `editorial.channel_desc`, 2 `editorial.channel_set`, 3 `editorial.pub_follow_op`, 4 `editorial.missed_limit_set`, 5 `editorial.pub_follow_alert` |
| handles | `clock.tick`, `outcall.done`, `rt.started`, `channels.switch_set`, slots 0..3 (slot 4 is only folded) |
| emits | `channels.started`, `channels.ended`, `channels.check_wanted`, `channels.check_result`, `channels.alert`, `channels.story_refused`, `channels.refusal_text`, `outcall.want`, `clock.wake` |
| scratch | `CHAN_SYNC_SCRATCH_BYTES` (40,960 bytes) for wake computation and staged work |

The module is pure: no allocation, no writable static data, no I/O, and no calls into other modules.
Its event folds for started, left, ended, carousel ready, switch set, quota, looks, pictures and alerts are in the helper `systems/posting/channels/chan_sync_fold`,
its public selectors in `systems/posting/channels/chan_sync_base`.
A descriptor by hand that names no service leaves the last one in place, so the answer of a call that is still out is noted.
It never compares channel names or channel numbers; it reads `mode`, `outcome_class`, `service`, `enabled`,
and `flags` from folded `editorial.channel_desc` records. Manual (`mode = 2`) and desk (`mode = 3`) publications
are ignored and counted in `ignored`.

Because subsystem `channels` may not depend on `editorial` module code, `chan_sync` emits `channels.ended`,
`channels.check_wanted`, `channels.check_result`, and `channels.alert`. When the composition root is built,
`editorial.publications` turns those entries into `editorial.pub_*` facts.

## Behaviour

- **Cutover switch:** every channel starts with `switch_on = 0` (off). While off, no `SEND` or `PUBLISH_STEP`
  leaves for that channel. A setting that disables the channel, takes it off the API or gives it another service turns the switch off in
  the same fold (`chan_sync_setting_shuts`), so opening a channel again never sends. Due publications wait and `chan_sync_waiting` reports `switch_off` and `CHAN_WAIT_SWITCH_OFF`.
- **One in flight per channel:** on each `clock.tick` of known time, each usable idle channel starts at most one
  call (`outcall.want` with `attempts_max = 1`). Multiple idle channels start in the same tick.
- **Outcomes:**
  - `OK`: `channels.ended(LIVE)` with `remote_id` tail (or `CONTAINER_READY` for step 1 of a `TWO_STEP` channel,
    saving the container id up to 31 bytes for step 2). A 2..4 image post on a `TWO_STEP` channel sends each image
    as a carousel item first (`ref` empty for slot 1, `"1".."3"` for later slots), then a carousel container
    (`ref = "carousel"`), then `PUBLISH_STEP`; each item answer emits the ordinary `channels.ended` with its real
    container id and a separate `channels.carousel_item_ready` (`pub_id`, `channel`, `slot` 1..4, `total` 2..4,
    container id tail 1..31 bytes) and the item stage advances from that entry. A single image uses the existing
    single-container path.
  - **Quota gate:** before the first `SEND` of a `TWO_STEP` publication, if that channel has no cached publishing
    limit reading or the last reading is over one hour old (or `used >= total`), `chan_sync` sends a quota `CHECK`
    (zero `pub_id`, `ref = "quota"`, `step = SINGLE`) and does not send the post while the reading is full. A full
    reading (`used >= total`) waits with reason `CHAN_WAIT_QUOTA` (`quota` in `chan_sync_waiting`), keeping a cached
    reading for an hour and retrying after the oldest recorded live post leaves the 24-hour window or after 3,600 s
    at most, never in a tight loop. A successful reading is `channels.quota_read` (`channel`, `used`, `total`,
    `read_utc`) and a failed check is `channels.quota_failed` (`channel`, `result`, `wait_s`, `outcall_outcome`);
    the matching `channels.ended` carries the ordinary call result and an empty remote id tail.
    Each successful `LIVE` on a `TWO_STEP` channel records its time in a 128-entry ring and bumps the cached usage.
  - **Unknown containers:** a container `SEND` answer that is unknown/lost/bad with a known remote id saves that id
    and asks for a status `CHECK`; a `PRESENT` status resolves the item into `channels.carousel_item_ready` (or
    container ready),
    while no id / no resolution gives up without repeating the container.
  - `UNREACHABLE` / `TIMEOUT` with `DONE_FLAG_NOT_SENT` and non-5xx status: `RETRY` (`retryable = 1`),
    backoff 60 s doubling to 900 s.
  - `LIMITED` with `attempts = 0`: `QUEUE_BUSY` (`retryable = 1`, wait 5 s); stays due and does not count as failure.
  - `KEY_LOCKED`, `KEY_AWAY` (the key store gave no key, nothing left): `QUEUE_BUSY` too, but the channel holds, not the post. The try is
    given back, no failure and no quota is counted, the step and its containers stay. `KEY_LOCKED` holds every channel, `KEY_AWAY` this
    one, for `CHAN_SYNC_KEY_NET_S` (900 s) at most. `channels.store_seen` open ends the hold at once; a channel that got no key twice
    although the store was open waits 10 s, 20 s and so on up to the net. A post that is too late is told also while it holds. A missing key
    and a right the store refuses are no wait: they stop the channel. When `store_seen` finds the channel's own key, which an earlier look
    found missing, unusable or refused, or finds another version of it, a channel stopped for a missing key (`NOT_CONFIGURED`, no other
    reason) goes on: one try for each version, then a new alert. Another channel's key changes nothing. A channel whose key does not come
    from the store, and every such stop without a store, waits for a person. While it holds nothing starts:
    no send, no look, no token, no quota call. `chan_sync_waiting` names the reason (`CHAN_WAIT_KEY_LOCKED`, `CHAN_WAIT_KEY_AWAY`).
  - `LIMITED` with `attempts > 0`: `RATE_LIMITED` (`retryable = 0`), channel hold `max(retry_after_s, 360)` clamped
    to 3,600 s; stays due.
  - `REFUSED` / `TOO_LARGE`: `CONTENT_REFUSED` (`retryable = 0`); never repeated. A local (`NOT_SENT`) story refusal
    with code 5 (no image) or 6 (many images) also emits `channels.story_refused` with reason 1 or 2 after
    `channels.ended`; far-side HTTP error codes do not emit it.
  - `UNAUTHORIZED` / `NOT_CONFIGURED`: `AUTH_REFUSED` (`retryable = 0`); halts only that channel and emits
    `channels.alert` (`stopped = 1`). The item stays queued and leaves after a person switches the channel on; an
    unknown item that was being checked is checked again. A codec that can refresh also sets `done_arg.flags`
    `CHANNELS_DONE_FLAG_REFRESH` (8) on its unauthorized answer (`gbp` on HTTP 401, not 403).
  - **A refused edit or deletion is about one message.** The codec answers `REFUSED`, not `UNAUTHORIZED`, the item is freed, the
    channel goes on, and `chan_sync_fold` does not count it in the failure streak. `pub_follow` raises the alert that names the
    message. Only a send, a check or a token call shows that the right to post is gone; a bad key halts whatever the call was.

    | Answer to | Telegram | Google | Facebook |
    |---|---|---|---|
    | deletion: gone already | 400 `message to delete not found`: deleted | 404: deleted | code 100: refused |
    | deletion: refused | 400, 403: refused | 400, 403: refused | codes 10, 100, 200..299, 368: refused |
    | edit: refused | 400, 403: refused | 400, 403, 404, 200 `REJECTED`: refused | codes 10, 100, 200..299, 368: refused |
    | edit: nothing to change | 400 `message is not modified`: done | - | - |
    | key is bad | 401, 404: halt | 401: new token, then halt | code 190: halt |
    | too many calls | 429: wait | 429: wait | 429, codes 4, 17, 32, 613: wait |
    | 5xx, cut, no sense | unknown | unknown | unknown, also codes 1, 2 and any other |

    Instagram and Viber have neither: their codecs refuse both before any call, their channels lack `CAN_EDIT` and `CAN_DELETE`, and
    `pub_follow` asks a person at once.
  - **First token (service 3):** `chan_sync_takes_token` names the services whose access token is fetched, not kept in
    the key book. Such a channel asks for its token before a send, an edit, a delete or a check, not after a failed one. The
    post stays due and unstarted while the token is on its way, so the missed limit, the gap, a withdrawal and the approval
    check directly before the call all count again after it.
    - A token is held from the refresh until 300 s before it runs out, at least 60 s and at most the 3,600 s that count.
      `rt.started` forgets it, because the driver keeps it in memory only.
    - A look of `channels.watch` that ends `UNAUTHORIZED` or `NOT_CONFIGURED` asks for a token too, also while the channel is
      switched off for posts, never while it is stopped. One failed look asks once; a restart forgets it.
    - One refresh flies at a time in the whole book, and one starts per channel in 60 s.
    - Token host not reachable, 429, 5xx, timeout or lost answer: `RETRY` after 60, 120, 240, 480, 900 s, no halt and no
      alert; the fifth failure in a row halts with `REPEATED_FAILURE`.
    - Refused refresh (400, 401, 403), a missing key, or an answer without a token: the channel halts, and nothing is asked
      again until a person switches it on.
    - A restart after the refresh has left drops it without a halt and asks again. A refresh that has not left stays.
    - `NOT_CONFIGURED` on a normal call means that the driver has no token: the call is repeated after a new refresh, once.
      A call that waited over a restart leaves without the token, because the restart dropped it. It is repeated the same way,
      also when the last refresh is younger than the refresh floor.
  - **Token refresh:** when an unauthorized answer carries `CHANNELS_DONE_FLAG_REFRESH`, the channel has not
    spent its current refresh (`refresh_used = 0`), and at least `CHAN_SYNC_REFRESH_FLOOR_S` (600) seconds of
    stored entry-head time have passed since the last refresh started, the channel halts, the answered call ends
    `UNKNOWN` (`BAD_ANSWER`, so a send is never repeated), and the channel marks `refresh_pending`. On a `listing`
    channel the send is checked later; on any other channel, and for an edit or a delete, it emits
    `channels.alert(UNKNOWN_GAVE_UP)`, so the publication waits for a person. The next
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
    - The next three lines hold for a service that does not fetch its first token.
    - Refresh not captured, HTTP 400, bad answer, or timeout: the channel stays halted, one
      `channels.alert(AUTH_EXPIRED, stopped = 1)` is emitted, and nothing is retried.
    - Restart (`rt.started`) after the refresh has left: clears the refresh item, keeps the halt and
      `refresh_used = 1`, emits one `channels.alert(AUTH_EXPIRED, stopped = 1)`, and sends no second refresh.
      Restart before the refresh tick keeps `refresh_pending` and asks once on the next tick. Restart after a
      captured refresh and before the first authorized answer keeps `refresh_used = 1` and the cleared halt.
  - `UNKNOWN` / `LOST` / `BAD_ANSWER` / exchanged timeout / 5xx / ambiguous flags: `UNKNOWN` (`retryable = 0`).
- **Repeated failure:** 5 consecutive failures on a channel halt that channel and emit
  `channels.alert(REPEATED_FAILURE, stopped = 1)`. Any success resets the streak. A refusal of our own before a call
  (`CONTENT_REFUSED` or `NOT_CONFIGURED` with HTTP status 0) neither counts nor resets it: it says nothing about the channel.
- **Missed limit:** a new post is not sent when its due time lies more than the missed limit back (`editorial.missed_limit_set`,
  21,600 s when unset; the shared rule is `systems/posting/shared/posting_missed`). It is judged when the post would leave,
  not while the channel is off or stopped. The tick then emits `channels.refusal_text` with the reason in words and
  `channels.ended(CONTENT_REFUSED)` with `call = 0`, and the item leaves the queue; at most one post per tick. An edit and a
  delete have no limit, so a cancelled event always comes down.
- **What a person has does not leave:** `editorial.pub_follow_alert` takes a waiting edit or delete of that post, revision and
  channel out of the queue (`due_utc` = 0, still `DUE`). A call in flight stays. A new `editorial.pub_follow_op` puts it in again.
- **Lost right:** an edit or a delete is refused like a late post when the channel's descriptor no longer has `CAN_EDIT` or `CAN_DELETE` at the
  moment the call would leave.
- **Nothing beside an older message:** right before every call that makes a post (send, container, publish) the sender asks
  `posting_content_out_of_pub`. Any answer but "nothing", or no row of its own and none free, and the call is refused before it is
  made. Changes and deletions do not ask.
- **Worked by hand:** `shared/posting_channel_mode` says which mode of `editorial.channel_set` and `editorial.channel_desc` counts.
  From the moment it is manual or desk nothing leaves for that channel, switched on or not. Each tick takes the oldest waiting item out of the
  queue: a post, an edit or a delete ends like a
  late post with its own words, a look that waits ends with `channels.alert(UNKNOWN_GAVE_UP)`. An edit and a delete end with the outcome
  `OUTCALL_OUTCOME_REFUSED`, a post with `OUTCALL_OUTCOME_OK`, which says that no call was made for it. A call in flight stays and its answer is noted.
  A call that the codec stopped at the last moment (`NOT_SENT`) goes back into the queue and is told by the next tick. Every item
  that is in the queue at the switch is marked, so it is handed over also when the channel is back on API before the next tick; what is
  put in after that goes out as usual. A post beside an older message ends with the words of the rule above, so nobody is asked to post it by hand.
- **The last look:** a new post is judged once more right before it leaves, also when its call was queued already
  (`posting_content_stays`). When it must stay, the codec stops the call (`NOT_SENT`) and the post goes back into the queue. A post that is too late, or
  whose day was made quiet after it was due, is refused by the next tick with the reason in words, and a person is told. A post of a channel that is
  switched off or disabled waits in the queue and goes when the channel is on again, if it may still go then. Edits and deletes are not judged.
- **Gap between posts:** a new post waits until `min_gap_s` of the channel descriptor has passed since the last new post that
  went out or may have gone out (`last_post_utc`, folded from stored `channels.ended` times, so a stop and a restart keep it).
  Edits, deletes and a post past the missed limit do not wait. A held post counts as `ready` in `chan_sync_waiting`. After a
  clock set back by more than the gap the post leaves.
- **A change waits for its order:** `editorial.pub_due` with `due_utc` 0 is a change of a live message. It is not queued: only its
  `editorial.pub_follow_op` is. A change that Simple leaves to a person has no such order, so nothing starts for it, also not when a
  stopped channel goes on.
- **Room in the queue:** new posts take at most 48 of the 64 places, edits and deletes 16, of which one channel holds at
  most 15. Each described API channel keeps a share of 3 places for posts and 1 for edits and deletes, so a stopped channel with
  a long queue never blocks another. An entry that finds no place is counted in `dropped` and noted per channel (`no_room`). When there is a place
  again the tick emits `channels.ended(QUEUE_BUSY)` with a zero `pub_id` and `call = 0` for one channel, `operation` `SEND` for
  posts or `EDIT` for edits and deletes, at most once in 60 s per channel; `editorial.publications` and
  `editorial.pub_follow` then offer what still waits. An entry that is queued already changes nothing when it comes again.
- **Starting a stopped channel:** `channels.switch_set` with `enabled = 1` clears the halt whatever its reason, also when
  the switch already reads on, and resets the failure streak and the spent refresh. The refresh floor and a wait set by
  the far side stay. If the cause is still there, the next call stops the channel again with one new alert. A restart,
  a timer and a replay never clear a halt; only a captured refresh does, for an expired authorization.
- **Live follow operations:** `editorial.pub_follow_op` queues `EDIT` or `DELETE` for one channel with the old
  remote id in the item's container field (31 bytes fit `channels_call_arg.ref`; a longer id falls back to the
  publication's `posting.content` remote id in codecs). `EDIT`/`DELETE` are never repeated after `UNKNOWN` or after a
  restart once the call has left: the restart ends the call `UNKNOWN` (`RESTART`) and emits `channels.alert(UNKNOWN_GAVE_UP)`. A
  `DELETE` answered 404 is success and is not sent again, unless the codec says that the key was refused (Telegram).
- **A changed service:** a go and an answer belong to a call by its number and operation. A descriptor that names another service
  while a call is out does not lose the answer; the channel goes on with the next post.
  A failed token call of the service before, and a reading of its limit that failed or is full, say nothing about the channel of now
  (`chan_sync_has_moved`): the call ends as `QUEUE_BUSY`, nobody is alerted, no failure is counted and nothing stops. A send or look that the service before refused for its key (no key, 401) says
  nothing about the channel of now: it goes again after a second, nobody is alerted and nothing stops. A change or deletion it refused
  does not go again by itself, because the message is at the service before: the channel stops and a person is alerted.
  A pause ("too many calls") belongs to the service that asked for it: a descriptor that names another service ends it, and a
  send that the service before refused with such a pause goes again after a second. A descriptor that names the same service again leaves it.
  A channel that comes back to the first service asks it again, and hears of the pause again when it still holds.
  An answer 5xx is no sure refusal, even when it names the key: then a person is asked. A look after a lost answer goes to the service
  of now. A restart does not know the service that was called and still judges by the service of now.
- **The step of a send** is chosen when the call leaves (`chan_sync_item_leaves_as`), not when the post is queued, so it fits the service
  that is called: a container for the photo network (`chan_sync_send_step`), else the whole post without the pictures an earlier service
  has taken. The service decides, not the `TWO_STEP` flag of a descriptor: the book keeps that flag set for the photo network and clear
  for every other service. The fold takes the step from the service in `channels.started`, so a container that an older log names for
  another service is a whole post, and a look keeps the step of its send. A container is never live, also when the channel is worked by a
  person by then: it is `CONTAINER_READY`, and the post goes back to a person unsent. Only an answer of the photo network to a container send is a container; from any other service a made
  message is online, is booked as live and is never sent again. A container of the service before is no live post:
  the post goes again as a whole one, also when the container was ready before the change and only its publish step was left.
- **A call that has not left:** the book folds `outcall.go`, so it knows which calls have left. On `rt.started` a call without a
  go stays in flight. `outcall.queue` still holds it, sends it once and gives one `outcall.done`, which settles it as usual.
  Nobody is asked, so no second call for the same post can come from an answer such as `send_again`.
- **Unknown and restart:** on `rt.started` a call that has left becomes `UNKNOWN` (`RESTART`).
  - For `listing` (`outcome_class = 1`): read-only `CHECK` calls run first at 60, 120, 240, 480, and 900 s
    (even if the publish switch is off, so rollback resolves unknowns safely).
    `PRESENT` ends live (or advances step 1 to step 2). `ABSENT` is no proof that the post was not made, because a new
    post may be listed late: the next look follows, and nothing is sent again. Only a container (step 1), which is not
    public, is made again after `ABSENT`. `REJECTED_AFTER` (the far side has the post and refused it) ends the send as
    `CONTENT_REFUSED` with the reason, without an alert, and nothing is sent again. After 5 looks (30 minutes) comes `channels.alert(UNKNOWN_GAVE_UP, stopped = 0)`,
    and a person decides.
  - The looks end earlier when the post soon stops making sense, that is at its due time plus the missed limit or at the start
    of its event (`posting.content`). When the next look would leave a person less than 15 minutes until then, the alert comes
    now. One look is always made, unless the far side asks for a wait that is too long. When it is too late anyway, all 5
    looks are made, because it still helps to know that the post is live.
  - For `record_only` (2) and `neither` (3): nothing is ever repeated and `channels.alert(UNKNOWN_GAVE_UP)` fires.
  - Two-step channels track `step` (1 container, 2 publish) separately so a step-2 restart checks step 2 only.
  - Carousel progress, the staged item container ids and the cached quota reading persist through
    `channels.carousel_item_ready`, `channels.quota_read`, `channels.quota_failed`, `channels.started`, and
    `channels.ended`, so replay and restart keep the same step and never duplicate a container.

## Selectors

- `chan_sync_channel_of`: descriptor and runtime state for channel 1..16 (`NULL` out of range).
- `chan_sync_switch_is_on`: whether the cutover switch is on.
- `chan_sync_in_flight`: currently active item for a channel (`NULL` when idle).
- `chan_sync_last_success`: timestamp (UTC seconds) of the last successful call.
- `chan_sync_last_success_remote`: far-side id bytes of the last successful call (0 and NULL when none; a success
  without an id clears it, up to 128 bytes).
- `chan_sync_last_failure`: timestamp, status, result, outcall outcome, and failure streak of the last failure.
- `chan_sync_waiting`: counts of waiting items (`switch_off`, `halted`, `disabled`, `busy`, `rate_limited`,
  `checking`, `ready`, `quota`) and primary wait reason (including `CHAN_WAIT_QUOTA`).
- `chan_sync_need` / `chan_sync_need_view`: `clockwake_probe` wake calculation.

## Limits and failure cases

| Limit | Value | Past the limit |
|---|---:|---|
| Channels | 16 | ignored / `NULL` / empty info |
| Waiting queue | 64 items, 48 of them new posts | `dropped` and `no_room`; offered again when there is room |
| Edits and deletes of one channel | 15 items | same |
| Age of a new post | the missed limit, 60..604,800 s | `CONTENT_REFUSED` with words, not sent |
| Check attempts | 5, fewer when time is short | `channels.alert(UNKNOWN_GAVE_UP)` |
| Check/retry backoff | 60..900 s | capped at 900 s |
| Rate-limit hold | 360..3,600 s | clamped to 3,600 s |
| Repeated-failure stop | 5 consecutive | halts channel + `channels.alert` |
| Refreshes without an authorized answer between | 1 | halts channel + `channels.alert`, no second refresh |
| Refresh floor per channel | 600 s between refresh starts | earlier refresh wanted halts + `channels.alert` |
| Refresh exchanges in flight, all channels | 1 | the next refresh waits for its end |
| Refresh starts of one channel that fetches its token | one in 60 s | the post waits |
| Life of a fetched token that is counted on | 60..3,600 s, less 300 s | asked for again before the next call |
| Step-1 container id | 31 bytes | treated as `UNKNOWN` (`BAD_ANSWER`) |
| Carousel images | 2..4 | >4 refused as `BAD_ANSWER`; 1 uses the single path |
| Quota reading age | 1 hour | re-read before the next publication |
| Quota window / ring | 24 hours / 128 live times | wait clamped 1..3,600 s |
| Question about a picture unanswered, or a "same" answer | 60 s | asked again |
| Questions about one post's pictures without a "same" | 5 | `CONTENT_REFUSED` with words, not sent |

## Files

| File | Content |
|---|---|
| `chan_sync.h` | module descriptor, sizes of the state, wake; includes the state and the selectors of `chan_sync_base` |
| `src/chan_sync_glue.h`, `src/chan_sync_glue.c` | `ev_module`, slot definitions, thunks, emits |
| `src/chan_sync_rules.c` | backoff, timer math, channel/item lookup |
| `src/chan_sync_classify.c` | generic `outcall.done` classification |
| `src/chan_sync_fold_misc.c`, `src/chan_sync_follow.c` | event folds with bounds checks |
| `src/chan_sync_tick.c`, `src/chan_sync_done.c`, `src/chan_sync_start.c` | event handlers |
| `../chan_sync_base/src/chan_sync_token.c` | how long a fetched token counts and when the next is asked for |
| `../chan_sync_base/src/chan_sync_picture.c` | the row and the gate of the question about a replaced picture |
| `../chan_sync_base/src/chan_sync_places.c` | the places, the shares and who has room again |
| `src/chan_sync_late.c` | refusal of a late post, room signal and its wake |
| `src/chan_sync_quota.c` | quota reply, decision and start handling |
| `src/chan_sync_need.c` | wake probe and scratch helpers |
| `../chan_sync_base/src/chan_sync_select.c` | public selectors |
| `tests/chan_sync_bench.h`, `tests/chan_sync_bench.c` | `evtest_kit` bench |
| `tests/chan_sync_*_test.c` | flow, outcome, restart, refresh, re-arm, selector, carousel, quota, and entry tests |
| `tests/chan_sync_refresh_test.c` | refresh request, capture, re-arm, loop bound, 10-minute floor, restart, replay |
| `tests/chan_sync_look_token_test.c` | the token that a look at a live post needs |
| `tests/chan_sync_token_test.c` | first token, its end, restart, a send that waited over a restart, refused key, side that is down, one refresh at a time |
| `tests/chan_sync_late_test.c` | missed limit, gap, and own refusals in the failure streak |
| `tests/chan_sync_room_test.c` | reserved places, room signal, repeated entries |
| `tests/chan_sync_rearm_test.c` | answer classes that clear or keep `refresh_used` |
| `tests/chan_sync_gosweep_test.c` | ignored go and answer events, terminal `outcall.done` outcomes, `rt.started`, second go, channels, refresh |
| `tests/chan_sync_fuzz.c` | fuzz target folding extreme stored records and refresh answers first |
