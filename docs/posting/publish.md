# Posting publish effect, unknown outcomes, and cutover

*Design note for issue 329 · status: `chan_sync`, `chan_watch`, codecs, and `outcall.queue` are wired into `posting_system`; see end for gaps*

This note describes how `systems/posting` publishes an approved post over an API channel, handles unknown outcomes,
tells rate limits from content refusals, edits or deletes live posts, and cuts over from an earlier publisher.
It follows [records.md](records.md), [channels.md](channels.md), [token-refresh.md](token-refresh.md),
[docs/architecture.md](../architecture.md), `lib/mod/outcall/README.md`, and `systems/outside/d1/d1_sync`.
Desk channels (`mode = 3`, `outcome_class = 4`) are out of scope here; see [desk.md](desk.md).
Manual channels (`mode = 2`, `outcome_class = 0`) enter `pub_waits_person` via `manual` with no wire call.

## 1. The publish effect step by step (API channel)

One approved `(post_id, revision)` on an API channel (`mode = 1`) moves from `editorial.pub_due` to
`editorial.pub_live` through the existing `outcall.queue` and `lib/drv/https` chain.
Names marked *(proposed)* are not yet in [records.md](records.md); their byte layouts belong to the catalog task.

```mermaid
sequenceDiagram
    participant E as editorial (schedule / publications)
    participant S as chan_sync
    participant Q as outcall.queue
    participant R as <chan>_request
    participant D as lib/drv/https
    participant P as <chan>_parse
    E->>S: editorial.pub_due
    S->>Q: outcall.want (attempts_max=1)
    Q->>R: outcall.go (on clock.tick)
    Q->>S: outcall.go (go_seq)
    S->>E: report in_flight *(proposed)*
    E->>E: editorial.pub_in_flight
    R->>D: outcall.request (templates only)
    D->>P: outcall.answered (exchanged, status, body/blob)
    P->>Q: outcall.result
    Q->>S: outcall.done
    S->>E: report live/failed/unknown *(proposed)*
    E->>E: editorial.pub_live / pub_failed / pub_unknown
```

1. **Ready to send (`editorial.pub_due`).** After `editorial.post_approved` and `editorial.post_scheduled`,
   `schedule` checks `content_hash` and emits `editorial.pub_due` (`mode = 1`, `attempt = 0`).
   For a `manual` channel (`mode = 2`), `manual` moves it straight to `editorial.pub_waits_person` (`reason = 1`).
2. **Reactor check (`chan_sync`).** The channel's `chan_sync` instance sees `editorial.pub_due`.
   It verifies the channel's publish switch is on *(proposed; see §7)*, the channel is not halted for auth failure,
   and no call is already open for that channel.
   It emits `outcall.want {call, service, operation, budget_ms, attempts_max = 1, arg}` and `clock.wake`.
   Setting `attempts_max = 1` keeps retry timing and `CHECK`-before-repeat policy inside `chan_sync`, matching
   `systems/outside/d1/d1_sync`.
3. **Queue slot and send tick (`outcall.queue`).** `outcall.queue` folds `outcall.want` into one of its 16 slots
   (services 1..8). On the next `clock.tick` of known time with the service idle and holds at 0, it emits
   `outcall.go {starts, start_by_us, deadline_us, call, service, operation, budget_ms, attempt, arg}` and sets
   `lost_left_s` (21..35 s; 30 s for the 10 s default, 31 ticks after go; 35 s for a 15 s write budget).
4. **Request codec (`<chan>_request`) and in-flight record.** `<chan>_request` turns `outcall.go` into
   `outcall.request` naming secret templates only (never secret bytes), and adds `pub_id` in hex when the channel
   accepts a client idempotency key.
   `chan_sync` reports the flight *(proposed)* so `publications` emits `editorial.pub_in_flight` with
   `call_seq = outcall.go.seq`, `deadline_utc`, `call`, `attempt`, `channel`, and `actor = 1`.
5. **Stored before the driver acts.** Before `lib/drv/https` opens a socket, the raw event file holds
   `editorial.pub_due`, `outcall.want`, `outcall.go` (with `seq` and `starts`), `outcall.request`, and
   `editorial.pub_in_flight` (`docs/architecture.md` §10). Replay trusts the stored answer and never re-runs the driver.
6. **Exchange (`lib/drv/https`).** The driver fills path, authorization, and body templates from `lib/drv/secrets`
   for the request host only, checks the 5,000 ms monotonic `start_by` wait and wall-clock sync, performs one HTTPS
   exchange, wipes `work`, checks the answer for echoed secrets, and pushes `outcall.answered` (`exchanged`, `status`,
   `retry_after_s`, and body inline up to 65,400 B or as blob up to 1 MiB with `io.blob_stored`).
7. **Parse (`<chan>_parse`).** `<chan>_parse` reads `outcall.answered` and emits
   `outcall.result {go_seq, retry_after_s, commands, http_status, outcome, exchanged, done_arg}`.
   For a `TWO_STEP` channel, step 1 returns a container id in `done_arg`; step 2 sends a second `outcall.want`
   through the same chain to publish that container.
8. **Close call (`outcall.queue`).** `outcall.queue` folds `outcall.result`, emits `outcall.done`, and closes the
   slot. It repeats nothing when `exchanged` is non-zero or `attempts_max = 1`.
9. **Confirm (`chan_sync` and `publications`).** `chan_sync` matches `outcall.done` by `(call, service, operation)`.
   On `OUTCALL_OUTCOME_OK` (after step 2 for `TWO_STEP`), it reports success *(proposed)* so `publications` emits
   `editorial.pub_live` (`actor = 1`, `confirmed = 0`, `remote_id`, `url`).
   Later, `watch` schedules read-back on `listing` channels and records `pub_live` with `confirmed = 1`.

## 2. Unknown outcomes by outcome class

"Unknown" means a call may have left the host and changed the far side without a definitive answer:
`exchanged == 1` with `OUTCALL_OUTCOME_TIMEOUT (3)`, `OUTCALL_OUTCOME_BAD_ANSWER (4)`, or HTTP 5xx;
`OUTCALL_OUTCOME_UNKNOWN (9)` (in flight at restart, `AGAIN`, or outcome > 10); or `OUTCALL_OUTCOME_LOST (10)`
(`lost_left_s` reached 0).
`outcall.queue` never repeats such a call, and [records.md](records.md) §3 refuses `unknown -> due` and
`unknown -> in_flight`.

Check timings below follow `systems/outside/d1/d1_sync`'s backoff shape as **proposed defaults**:
`clock.wake` schedules read-backs at 60 s, 120 s, 240 s, 480 s, and 900 s (5 checks, within `pub_unknown.checks_done`
limit 16; `d1_sync` uses the same 60 s doubling to 900 s cap).

| Class (code) | Check | Repeat when | Give up | Person sees |
|---|---|---|---|---|
| `listing` (1), 1-step | `chan_sync`: `check_wanted`; list posts | Never auto; absent only asks for the next look | 5 checks | `checks_done`; `reason = 2` |
| `listing` (1), container | List pending containers if API allows | Absent/expired (unpublished; may orphan) | 5 checks | Container step; `reason = 2` |
| `listing` (1), publish | `chan_sync`: `check_wanted`; list media | Never auto; absent only asks for the next look | 5 checks | Publish step; `reason = 2` |
| `record_only` (2) | None (no listing API) | Never auto; person marks absent | 0 checks | `reason = 2`: link or absent |
| `neither` (3) | None (no listing, no undo) | Never auto; person checks outside | 0 checks | `reason = 2`: duplicate risk |
| `desk` (4) | `apps/desk` read-back ([desk.md](desk.md)) | Never auto ([desk.md](desk.md)) | Per lease | `reason = 2`/`3` + hash |
| `manual` (0) | None (no wire call) | Person records or retries | N/A | Starts `reason = 1` + pack |

Channels: `listing` 1-step is Business profile and Social page feed; `listing` `TWO_STEP` (container then publish) is Photo network;
`record_only` is Messaging bot and Broadcast; `neither` is reserved for future one-way APIs.
All 5-check schedules use `clock.wake` at 60, 120, 240, 480, and 900 s.

A list without our post is no proof that it was not made. No service says how soon a new post is listed, so the machine never sends
a second time on the strength of an empty list. After 5 looks (30 minutes) a person decides, and earlier when the post would soon stop
making sense: a person keeps at least 15 minutes before the event starts or the missed limit ends. A row in the list counts as ours only
when it was made after the first send of the post began ([chan_sends](../../systems/posting/channels/chan_sends/README.md)) and text or title match;
for Google also the date and time of the event.

`pub_unknown.reason` records why the call became unknown: `1` restart, `2` lost, `3` timeout after send,
`4` bad answer, `5` worker lease expired.
On escalation, `publications` emits `editorial.pub_waits_person` (`reason = 2`) and `notify.raise`.

## 3. Idempotency on the wire

Inside Simple, `pub_id` (first 16 bytes of `SHA-256(post_id || revision_le32 || channel)`) guarantees at most one
`Publication` record per approved revision and channel ([records.md](records.md) §5).
On the transport, `outcall.go.seq` identifies each individual HTTP call (`docs/architecture.md` §10).
Outside Simple, channels fall into three wire-deduplication tiers:

| Tier | Where it applies | How duplicate protection works |
|---|---|---|
| Client key | APIs accepting a caller key | Codec sends hex `pub_id`; do not assume the first five kinds honor it unless their codec confirms. |
| Listing match | `listing` (1) channels | Read-back matches text, times, or a short visible marker; no secret or private id is published. |
| No recognition | `record_only` (2), `neither` (3) | Resend duplicates the post; never auto-retry if `exchanged == 1`; person resolves. |

## 4. Rate limits, content refusals, auth failures, and outages

`lib/drv/https` never inspects HTTP status codes or retries on its own.
`<chan>_parse` maps HTTP status and body error codes to `outcall` outcome codes (`lib/mod/outcall/catalog/outcall_catalog.h`).
`chan_sync` reacts by class:

| Status / driver condition | Outcome | `exchanged` | Reactor and state action | `posting` tool view |
|---|---|---|---|---|
| 2xx, parsed id / container | `OK` (0) | 1 | `pub_live` (`confirmed = 0`) after final step; queue `watch` | `live`, link/`remote_id`, confirmed |
| 429 / rate-limit body code | `LIMITED` (7) | 1 | Wait `max(Retry-After, 360 s)` <= 3,600 s; check first if unsure | `rate_limited`, next retry time |
| Queue full / bad service | `LIMITED` (7), `attempts = 0` | 0 | Nothing sent; stay `pub_due`, wake next tick | `queued_busy`, waiting for slot |
| 400, 403 policy, 404 (not Telegram), 406, 415, 422 | `REFUSED` (1) | 1 | No repeat; `pub_failed` (`retryable = 0`), sanitized reason | `refused`, reason, edit needed |
| 413; an answer over the buffer in an Instagram step before publishing | `TOO_LARGE` (5) | 1 | No repeat; `pub_failed` (`retryable = 0`), sanitized reason | `refused`, size limit exceeded |
| 401 / 403 auth; Telegram 404, and 400 for no such chat or no right there | `UNAUTHORIZED` (6) | 1 | Halt channel; 1 refresh, else the post waits | `waiting, the channel is stopped` |
| Missing secret (`HTTPS_NO_SECRET`) | `NOT_CONFIGURED` (8) | 0 | Halt channel only + alert; the post waits | `waiting, the channel is stopped` |
| Pre-write connect/TLS/start-by | `UNREACHABLE` (2), `TIMEOUT` (3) | 0 | Backoff 60..900 s; `retryable = 1` -> `pub_due` | `retrying`, next time |
| 500, 502, 503, 504 | `REFUSED`/`TIMEOUT`/`UNKNOWN` | 1 | Outage: `pub_unknown` (`reason = 3`/`4`); honor `Retry-After` | `unknown`, outage, next check |
| Restart, `AGAIN`, `LOST`, echo hit, any other answer over the buffer or not stored | `UNKNOWN`/`LOST`/`BAD_ANSWER` | 1 | Never repeat; `pub_unknown` (`1`/`2`/`4`), see §2 | `unknown`, check status |
| Build refusal (`http_status = 0`) | `REFUSED` (1) | 0 | Codec rejected before send; `pub_failed` (`retryable = 0`) | `refused`, local build error |

Two safety rules apply across every row:
- **Sanitized error text.** `pub_failed.error` and `pub_waits_person.note` carry at most 512 B of sanitized text;
  never a credential, header value, or secret length ([token-refresh.md](token-refresh.md)).
- **`retryable` rule tension.** [records.md](records.md) §2 says `pub_failed.retryable` is `1` only when nothing left
  the host (`exchanged == 0`). For HTTP 429 (`exchanged == 1`), the far side explicitly declined to process the call,
  yet setting `retryable = 1` would bend that rule (see Open Question 3).

## 5. Where the reactor lives and queue capacity

**Decision (matches [records.md](records.md) §6):** `chan_sync` lives in `systems/posting` subsystem `channels`
(scope 2) with one shared `outcall.queue` instance, not inside `systems/outside`.

Reasons:
- `systems/outside` already uses 4 of 5 subsystem slots (`EV_MAX_SUBSYSTEMS = 5`: `icash`, `d1`, `viva`, `sync`).
  Adding 5 API channel subsystems there cannot fit, and sharing its last slot couples posting faults and wakes to venue
  POS, reservations, and payment sync.
- Inside `systems/posting`, the layout stays at 4 of 5 subsystems (`editorial`, `channels`, `watch`, `assist`) and
  16 of 20 instances in `channels` (5 × `chan_sync`, 5 × `<chan>_request`, 5 × `<chan>_parse`, 1 × `outcall.queue`).

**Resulting capacity:**
- `OUTCALL_QUEUE_SLOTS = 16` calls queued or in flight across all 5 API channels combined.
- `OUTCALL_QUEUE_SERVICES = 8` services (`1..8`), leaving 3 spare slots above the first 5 API channels.
- `lib/drv/https` adds a driver-side request queue of `HTTPS_QUEUE = 8` requests.

**When the queue is full:** `outcall.queue` emits `outcall.done {outcome = OUTCALL_OUTCOME_LIMITED (7), attempts = 0}`
at once without queuing or sending anything.
Because nothing left the host, `chan_sync` leaves the publication in `pub_due` (it does not emit a permanent failure),
sets a short backoff wait, and posts `clock.wake` to re-submit when slots free.

**When the queue of `chan_sync` is full:** it has 64 places for all channels; new posts take at most 48, edits and deletes 16,
and each API channel keeps a share of 3 and 1 of them, so a stopped channel never blocks another. A `pub_due` without a place stays `due` in the book. When a place is free, `chan_sync` emits
`channels.ended(QUEUE_BUSY)` with a zero `pub_id`, and `publications` (or `pub_follow` for an edit or a delete) offers it again.

Repeated saturation raises `notify.raise` `0x0B01` ([records.md](records.md) §7).
If active API channels exceed 8 or one channel's traffic starves others, split API channels into a second system
(`systems/posting_channels`) with one subsystem per channel.

## 6. Edits and deletes after a post is live

When a calendar event changes after a publication is `pub_live`, `drafting` computes a new `source_hash`, emits
`editorial.post_stale` for the old revision, and drafts `revision + 1` via `editorial.post_drafted`.
A person must approve the new revision before anything goes out.
When a calendar event is removed or cancelled, `drafting` emits `editorial.post_withdrawn` (`reason` 2 or 3, `actor = 1`).
When it is hidden, a live post stays online, also with a correction waiting or approved, and a person gets an alert.

Generic modules read descriptor flags `CAN_EDIT` (bit 0) and `CAN_DELETE` (bit 1) from [channels.md](channels.md) §1
and never compare channel names:

| Event | Flag | Channels | Action |
|---|---|---|---|
| Approved `revision + 1` | `CAN_EDIT = 1` | Business profile, Social page feed, Messaging bot | Edit via `remote_id`; if empty, notify a person |
| Approved `revision + 1` | `CAN_EDIT = 0` | Broadcast, Photo network | Publish new `pub_id`; alert person old post remains live |
| Withdrawn / removed / cancelled | `CAN_DELETE = 1` | Business profile, Social page feed, Messaging bot | Delete via `remote_id`; else check/ask |
| Withdrawn / removed / cancelled | `CAN_DELETE = 0` | Broadcast, Photo network | Notify a person (`notify.raise`) to remove manually |
| Edit or delete | `mode = 2` or `3` | Manual, Desk | Flags are `0`; always notify a person in `posting` |

Because [records.md](records.md) §3 allows no transition out of `pub_live` except `pub_live` (`confirmed = 1`),
in-place edits and deletes of an already-live post need companion tracking events or a follow-up revision record
(see Open Question 4).

## 7. Cutover rule

**Rule:** exactly **one publisher per channel** at any time.
Simple and an existing publishing tool never both hold active publish permission for the same channel.

**Per-channel publish switch:** each channel has a runtime publish switch stored as state from a
person-only event (`channels.switch_set`, kind 8192 in `posting.channels`, distinct from
`editorial.channel_set.enabled` which stops drafts too).
It starts **off** (`shadow`) for every channel and is displayed in the `posting` tool (`shadow` or `on`).
While `shadow`:
- `drafting`, `rules`, `editorial.post_approved`, and `schedule` run normally.
- Drafts can be inspected and compared side by side with what the old publisher posted.
- `chan_sync` sends **nothing** (`outcall.want` and `outcall.request` are suppressed; `pub_due` waits or logs shadow).
No config file flag or system/worker event may flip the switch on. The call of the owner writes `channels.switch_asked`; `editorial`
answers it with the list of what would go out by itself, or, when nothing would or the call carries the code of that list, writes
`editorial.switch_agreed`. Only then does `chan_setup` write `channels.switch_set` with `enabled` 1. Disabling a channel, or giving it to
people or the desk, writes `channels.switch_set` with `enabled` 0.

**Cutover day order (one channel at a time):**
1. Review shadow drafts against recent posts from the old publisher; verify text, images, times, and credentials.
2. Stop the old publisher for that channel only (disable its schedule, job, or token use for that destination).
3. Confirm the old publisher is stopped: wait past one full publishing cycle, verify no new post appeared from it,
   and record that confirmation in the operator log.
4. Turn Simple's publish switch **on** for that channel (person-only event through `posting`).
5. Watch the first approved publication move `pub_due` -> `pub_in_flight` -> `pub_live` (and `watch` confirmation
   for `listing` channels).

**Rollback:** turn Simple's publish switch **off** (person-only event).
Confirm no publication for that channel is `pub_in_flight` or `pub_unknown`; resolve every `pub_unknown` first so the
old publisher cannot duplicate a post that already landed.
Only then re-enable the old publisher for that channel.

## 8. Failure walk-throughs

**Host restarts while a call is in flight.** On `rt.started`, `outcall.queue` ends every call in flight with
`outcall.done {OUTCALL_OUTCOME_UNKNOWN (9)}`. Queued wants and `repeat` calls stay queued (and `lib/drv/https`
replies `HTTPS_AGAIN` if a stored request arrives again). A queued want has not left: `chan_sync` keeps the post in
flight, the want goes at the next tick, and nobody is asked. For a call that has left, `chan_sync` reports unknown so `publications` emits
`editorial.pub_unknown` (`reason = 1`). No resend happens. `listing` channels schedule a check via `watch`;
`record_only` and `neither` channels escalate straight to `pub_waits_person` (`reason = 2`).
A restart also clears in-memory taken tokens ([token-refresh.md](token-refresh.md)), so the Google channel fetches a
new one before its next call. A Google call that waited in the queue goes without a token, is not sent, and is repeated
after a new token. A new token is asked for at most once in 60 seconds.

**Answer is lost after the far side accepted.** Either `lib/drv/https` reports `TIMEOUT` with `exchanged == 1`,
or `outcall.queue`'s `lost_left_s` hits 0 and emits `OUTCALL_OUTCOME_LOST (10)`. `chan_sync` emits
`editorial.pub_unknown` (`reason = 2` or `3`). On a `listing` channel, `watch` lists recent posts, matches the
accepted post, and emits `editorial.pub_live` (`confirmed = 1`) without resending. On `record_only` or `neither`,
Simple cannot verify it and escalates to `pub_waits_person` (`reason = 2`) for a person to record the link.

**Far side accepts and later removes the post.** The publication already reached `editorial.pub_live`.
On a `listing` channel, a later `chan_watch` read-back fails to find `remote_id` twice in a row and emits
`channels.gone` plus `channels.alert` (keeping `pub_live` unchanged per [records.md](records.md) §8 question 3).
Simple never automatically reposts a removed publication; a person decides whether to withdraw the post or draft
a new revision (`revision + 1`) for fresh approval.

**Token runs out.** The Google channel replaces its access token before it runs out, so a post does not meet a 401. If the
token host does not answer, the post waits and is tried again. If a key is refused, the channel stops with one alert that names
the key. The rest of this section is the 401 that comes all the same.

**Credential expires mid-queue.** Wait-listed calls in `outcall.queue` go out one at a time.
The first call hits HTTP 401 (`OUTCALL_OUTCOME_UNAUTHORIZED (6)`), `chan_sync` halts that channel's remaining
`pub_due` posts, and submits one refresh exchange if configured ([token-refresh.md](token-refresh.md)).
If refresh returns `captured = 1`, the in-memory token slot is replaced in place and the channel resumes;
the failed HTTP 401 call still follows §2 if ambiguous, or requeues safely only when confirmed absent.
If refresh fails (`captured = 0`, HTTP 400, or `BAD_ANSWER`), the channel stays halted and other channels continue
unaffected. A post whose call was refused without a refresh stays queued. After a person renews the key and switches the
channel on again, the queued posts leave with `min_gap_s` between them, except new posts past the missed limit: those raise a
`post_missed` alert and wait for a new time.

**Person withdraws the post while its publication is in flight.** `posts` accepts `editorial.post_withdrawn`
(`reason = 1`, `actor = 2`), because `scheduled -> withdrawn` is allowed ([records.md](records.md) §3).
Because `outcall.request` is already in flight, Simple cannot cancel the wire call in progress.
When `outcall.done` arrives, the publication still settles honestly into `pub_live`, `pub_failed`, or `pub_unknown`
(never dropped or forced back to `due`).
If it lands `pub_live`, Simple flags the mismatch (`withdrawn` post with a `live` publication) and runs §6's delete
path when `CAN_DELETE = 1`, or asks a person to remove it when `CAN_DELETE = 0`.

## 9. Open questions

1. **Where the cutover publish switch lives.**
   - Options: (a) new entry `editorial.channel_publish_set` (`channel`, `mode`: `shadow`/`on`, `person`);
     (b) add a `publish_enabled` byte to `editorial.channel_set` before the catalog locks.
   - Recommendation: **(b)** before catalog lock to avoid a second config entry; **(a)** after lock so existing
     records stay unchanged.
2. **Report event entries from `chan_sync` to `publications`.**
   - Options: (a) add small internal report entries (`editorial.pub_flight_report`, `editorial.pub_live_report`,
     `editorial.pub_failed_report`, `editorial.pub_unknown_report`, `editorial.pub_wait_report`); (b) let
     `publications` fold `outcall.go`/`outcall.done` directly via cross-subsystem selectors.
   - Recommendation: **(a)**, matching `records.md` §6 ("reports to `editorial`/`watch`") and keeping `publications`
     decoupled from `outcall.queue` internals.
3. **`pub_failed.retryable` on HTTP 429.**
   - Options: (a) keep `retryable = 1` strictly for `exchanged == 0` and track rate-limit holds in `chan_sync` while
     keeping the publication in `pub_due` (never emitting `pub_failed`); (b) relax `retryable = 1` to include HTTP 429.
   - Recommendation: **(a)**, preserving the hard invariant that `exchanged == 1` never looks like "nothing left the host".
4. **Recording in-place edits and deletes of `pub_live` posts.**
   - Options: (a) keep the 6 fixed Publication states and add separate `edit`/`delete` action records tied to `pub_id`
     and `revision`; (b) add `editing`, `deleted`, or `removed` Publication states.
   - Recommendation: **(a)**, keeping the core publication state machine small and fixed.
5. **Visible marker for `listing` read-back matching.**
   - Options: (a) match by normalized text and event start/end time only; (b) append a short visible reference code
     (derived from `pub_id`) when a channel permits it.
   - Recommendation: **(a)** first so public copy stays clean; add **(b)** per channel only if collisions occur.
6. **`attempts_max` on `outcall.want` for publish writes.**
   - Options: (a) always `1` (matching `systems/outside/d1/d1_sync`), leaving all retry timing in `chan_sync`;
     (b) `2..3` so `outcall.queue` retries `exchanged == 0` transport failures immediately.
   - Recommendation: **(a)**, giving `chan_sync` one place for backoff, auth halts, and switch checks.
7. **Check count and schedule for `pub_unknown`.**
   - Options: (a) 5 checks at 60, 120, 240, 480, 900 s (total ~30 min), then `pub_waits_person`;
     (b) fill the full `checks_done` cap (16 checks).
   - Recommendation: **(a)**, surfacing stuck publications to a person within 30 minutes instead of hours.

## Built so far and open gaps


- §1: `channels` (`chan_sync`, `chan_watch`, codecs, `outcall.queue`) is wired into `posting_system`
  (`systems/posting/system`, `systems/posting/channels`).
- §5: `notify.raise` `0x0B01` is not emitted on queue saturation; `chan_sync` and `chan_watch` emit
  `channels.alert` instead, folded by `posting_alerts` into posting's open list (`systems/posting/channels`).
- §6: live-post follow is built: `drafting` emits attention for changed, removed, cancelled, or hidden live
  publications; `pub_follow` marks the post stale and emits `edit_wanted` revision + 1, approval of a later revision
  edits a live publication through `CAN_EDIT` and `remote_id` or publishes anew with an alert; withdrawal, removal,
  or cancellation deletes every live publication through `CAN_DELETE` and `remote_id` or alerts. `chan_sync` runs
  the edit/delete calls, treats a 404 delete as success, never repeats an `unknown` outcome, and `where` shows
  `superseded=1`, `state=withdrawn`, and `follow=<status>` (`systems/posting/editorial/pub_follow`, `pub_marks`,
  `posting_ask`, `posting_view`, `posting_alerts`, `systems/posting/channels/chan_sync`).
- §8: `tools/postshadow` compares an existing raw log against an export offline; no live cutover wiring exists (`tools/postshadow`).
- §8: a far-side removed live post is marked `gone` in `pub_marks` (its `publications` record stays `live` with its
  `remote_id` and address), shown by `where` with its time, kept gone on a later present-again answer, never re-sent,
  and its alert closes when a person withdraws the post (`systems/posting/editorial/pub_marks`, `posting_alerts`).
- §4/§7: channel status (`posting_status`) shows each channel's last success time and far-side id and last failure
  time, class and reason from `chan_sync` selectors (`systems/posting/channels/chan_setup`, `chan_sync`).
