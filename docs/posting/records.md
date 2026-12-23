# Posting system: records and vocabulary

*2026-12-20 · status: mostly built; see end of note for open gaps*

`systems/posting` announces a venue's calendar events on outside channels. It reads calendar facts through a local
selector copy and never changes calendar state. All outside calls use the existing `outcall.queue` and HTTPS driver
chain. Nothing is published without a person's approval through the MCP tool `posting`.

## 1. Vocabulary

| Term | Meaning |
|---|---|
| Post | What will be said about one calendar event on one channel (text, image variant names, language). |
| Publication | One attempt to place one approved post revision on one channel. |
| Channel | One outside destination (five API channels, plus manual and desk channels; see [channels.md](channels.md)). |
| Routing | State set by events that decides which `(brand, kind)` events produce drafts for which channels. |
| Draft | A post produced by `drafting` (or edited by a person) that is not yet approved. |
| Approval | A person's `editorial.post_approved` event binding one revision's content hash to publication. |
| Due | The state of a publication queued to be sent or handed to a person or worker now. |
| Live | A publication confirmed present on the outside channel, with a remote id or URL when available. |
| Unknown | A publication whose call may have changed the outside world; next steps follow its `outcome_class` ([channels.md](channels.md) §3). |

## 2. Catalog sketches

All entries below belong to subsystem `editorial` (scope 1, kinds from 4096) in the proposed `systems/posting`
system. Layouts follow `lib/rt/evcat`: fixed-width little-endian scalars aligned to their own size, explicit
`reserved` zero padding, `fixed_bytes <= 256`, `fixed_bytes` a multiple of 8 when tailed, and
`32 + fixed_bytes + tail_max_bytes <= 65536`. The 32-byte `ev_head` carries each record's timestamp (`time_us`) and
`cause`.

### Post entries

| Entry | Border | Fixed | Tail (max) | Total max |
|---|---|---|---|---|
| `editorial.post_drafted` | external | 224 B | text (8,192 B) | 8,448 B |
| `editorial.post_stale` | external | 32 B | none | 64 B |
| `editorial.post_approved` | external | 56 B | none | 88 B |
| `editorial.post_scheduled` | external | 32 B | none | 64 B |
| `editorial.post_rejected` | external | 32 B | text (512 B) | 576 B |
| `editorial.post_withdrawn` | external | 32 B | text (512 B) | 576 B |

`editorial.post_drafted` (224 B fixed + up to 8,192 B UTF-8 text tail = 8,448 B max):

| Offset | Size | Field | Type | Notes |
|---|---|---|---|---|
| 0 | 16 | `post_id` | `u8[16]` | Derived identity of `(event_id, channel, lang)` |
| 16 | 16 | `event_id` | `u8[16]` | Calendar event id (`calendar_catalog.h`) |
| 32 | 8 | `event_start_utc` | `i64` | Event start snapshot for display and lead time |
| 40 | 4 | `revision` | `u32` | 1..`UINT32_MAX`; increments on each re-draft |
| 44 | 4 | `editor` | `u32` | 0 for system draft; directory person id for edit |
| 48 | 2 | `text_bytes` | `u16` | Tail part: 0..8,192 bytes |
| 50 | 1 | `channel` | `u8` | 1..16 |
| 51 | 1 | `brand` | `u8` | 1..8 (matches `calendar.event_set`) |
| 52 | 1 | `kind` | `u8` | 0..3 (matches `calendar.event_set`) |
| 53 | 1 | `image_count` | `u8` | 0..4 |
| 54 | 2 | `lang` | `char[2]` | ISO 639-1 lowercase (matches `reservations`) |
| 56 | 1 | `origin` | `u8` | 1 system, 2 person |
| 57 | 7 | `reserved` | `u8[7]` | Zero |
| 64 | 32 | `source_hash` | `u8[32]` | SHA-256 of calendar inputs used for the draft |
| 96 | 128 | `images` | `char[128]` | Up to 4 image variant names (32 B each, ASCII, zero-padded) |

Remaining Post entries (offset, size, field, type, role/range):

- `editorial.post_stale` (32 B fixed, no tail, 64 B total):
  0,16 `post_id` `u8[16]`; 16,8 `cause_event_seq` `u64`; 24,4 `revision` `u32`;
  28,1 `reason` `u8` 1..6; 29,3 `reserved` `u8[3]`.
- `editorial.post_approved` (56 B fixed, no tail, 88 B total):
  0,16 `post_id` `u8[16]`; 16,4 `revision` `u32`;
  20,4 `person` `u32` 1..4,294,967,295; 24,32 `content_hash` `u8[32]`.
- `editorial.post_scheduled` (32 B fixed, no tail, 64 B total):
  0,16 `post_id` `u8[16]`; 16,8 `due_utc` `i64`; 24,4 `revision` `u32`;
  28,1 `channel` `u8` 1..16; 29,3 `reserved` `u8[3]`.
- `editorial.post_rejected` (32 B fixed + 512 B text tail = 576 B max):
  0,16 `post_id` `u8[16]`; 16,4 `revision` `u32`; 20,4 `person` `u32`;
  24,2 `note_bytes` `u16` part 0..512; 26,1 `reason` `u8` 1..4; 27,1 `actor` `u8` 1..2; 28,4 `reserved` `u8[4]`.
- `editorial.post_withdrawn` (32 B fixed + 512 B text tail = 576 B max):
  0,16 `post_id` `u8[16]`; 16,4 `revision` `u32`; 20,4 `person` `u32`;
  24,2 `note_bytes` `u16` part 0..512; 26,1 `reason` `u8` 1..4; 27,1 `actor` `u8` 1..2; 28,4 `reserved` `u8[4]`.

Field values:

- `post_stale.reason`: 1 event changed, 2 event removed, 3 event cancelled, 4 rule changed, 5 channel disabled, 6 a person edits, 7 the event of a post that is not
  online yet is no longer published (hidden or completed).
- `post_approved.content_hash`: SHA-256 of the draft's `text`, resolved `calendar.event_images_set` rows (`variant`
  and public `https://` `url`) for `images[0..image_count)`, and `lang`.
- `post_rejected.reason`: 1 person declined, 2 quiet day, 3 restricted term, 4 cadence limit. `actor`: 1 system, 2 person.
- `post_withdrawn.reason`: 1 person withdrew, 2 event removed, 3 event cancelled, 4 superseded. `actor`: 1 system, 2 person.
- Text tails of `post_rejected` and `post_withdrawn` hold an optional short explanation.

### Publication entries

| Entry | Border | Fixed | Tail (max) | Total max |
|---|---|---|---|---|
| `editorial.pub_due` | external | 48 B | none | 80 B |
| `editorial.pub_in_flight` | external | 40 B | none | 72 B |
| `editorial.pub_live` | external | 40 B | text (640 B) | 712 B |
| `editorial.pub_failed` | external | 32 B | text (512 B) | 576 B |
| `editorial.pub_unknown` | external | 40 B | none | 72 B |
| `editorial.pub_waits_person` | external | 32 B | text (512 B) | 576 B |

Field layouts (offset, size, field, type, role/range):

- `editorial.pub_due` (48 B fixed, no tail, 80 B total):
  0,16 `pub_id` `u8[16]`; 16,16 `post_id` `u8[16]`; 32,8 `due_utc` `i64`;
  40,4 `revision` `u32`; 44,2 `attempt` `u16` 0..100; 46,1 `channel` `u8` 1..16; 47,1 `mode` `u8` 1..3.
- `editorial.pub_in_flight` (40 B fixed, no tail, 72 B total):
  0,16 `pub_id` `u8[16]`; 16,8 `call_seq` `u64`; 24,8 `deadline_utc` `i64`;
  32,4 `call` `u32`; 36,2 `attempt` `u16` 1..100; 38,1 `channel` `u8` 1..16; 39,1 `actor` `u8` 1..2.
- `editorial.pub_live` (40 B fixed + 640 B text tail = 712 B max):
  0,16 `pub_id` `u8[16]`; 16,8 `live_utc` `i64`; 24,4 `person` `u32`;
  28,2 `remote_id_bytes` `u16` part 0..128; 30,2 `url_bytes` `u16` part 0..512;
  32,1 `channel` `u8` 1..16; 33,1 `actor` `u8` 1..3; 34,1 `confirmed` `u8` 0..1; 35,5 `reserved` `u8[5]`.
- `editorial.pub_failed` (32 B fixed + 512 B text tail = 576 B max):
  0,16 `pub_id` `u8[16]`; 16,4 `person` `u32`; 20,2 `http_status` `u16` 0..599;
  22,2 `error_bytes` `u16` part 0..512; 24,1 `channel` `u8` 1..16;
  25,1 `outcome` `u8` 0..10; 26,1 `actor` `u8` 1..3; 27,1 `retryable` `u8` 0..1; 28,4 `reserved` `u8[4]`.
- `editorial.pub_unknown` (40 B fixed, no tail, 72 B total):
  0,16 `pub_id` `u8[16]`; 16,8 `call_seq` `u64`; 24,8 `next_check_utc` `i64`;
  32,2 `http_status` `u16` 0..599; 34,1 `channel` `u8` 1..16;
  35,1 `reason` `u8` 1..5; 36,1 `checks_done` `u8` 0..16; 37,3 `reserved` `u8[3]`.
- `editorial.pub_waits_person` (32 B fixed + 512 B text tail = 576 B max):
  0,16 `pub_id` `u8[16]`; 16,8 `call_seq` `u64`; 24,2 `note_bytes` `u16` part 0..512;
  26,1 `channel` `u8` 1..16; 27,1 `reason` `u8` 1..5; 28,4 `reserved` `u8[4]`.

Field values:

- `pub_due.mode`: 1 API, 2 manual, 3 desk worker.
- `pub_in_flight.actor`: 1 system (`chan_sync`), 2 worker (`desk_jobs`). `call_seq` holds `outcall.go.seq` or `lease_seq`.
- `pub_live.tail`: `remote_id` bytes followed by `url` bytes. `actor`: 1 system, 2 person, 3 worker.
- `pub_failed.outcome`: matches `outcall` outcome codes (0 for non-HTTP failure). `retryable` is 1 only when nothing left
  the host. The error tail holds sanitized text, never a credential or header secret.
- `pub_unknown.reason`: 1 restart, 2 lost, 3 timeout after send, 4 bad answer, 5 worker lease expired.
- `pub_waits_person.reason`: 1 manual channel, 2 unknown unresolved, 3 login or challenge, 4 auth failed,
  5 desk content (the field object cannot be typed, is over 8,192 bytes, or carries images).

`editorial` also carries `editorial.rejected` (24 B fixed: `subject[16]`, `reason` 1..7, `reserved[7]`: 1 `FULL`,
2 `BAD_CHANNEL`, 3 `TOO_LONG`, 4 `TOO_MANY_IMAGES`, 5 `CUT_FIELD`, 6 `BAD_TRANSITION`, 7 `BAD_RULE`),
`editorial.desk_cleared` (8 B fixed: `person` u32 1..`UINT32_MAX`, `site_id` u16 1..65535, `reason` u8 1..11,
`reserved` u8), and `posting.answered` (MCP reply envelope, not built yet).

`editorial.posting_audited` and `editorial.posting_answered` carry `action` from 0 to 22: 21 is `clear` and 22 is
an unknown tool number. Audit records written before this change with action 21 were unknown tools; readers keep
reading 21 as `clear`.

## 3. States and transitions

States are fixed. Actors are `system` (pure module on event or clock tick), `person` (MCP tool `posting`), and `worker`
(`apps/desk`, the separate driven-browser app, via `assist` module `desk_jobs`).

### Post state table

| State | Entering event | Allowed next events | Actors |
|---|---|---|---|
| `draft` | `post_drafted` | `drafted` (edit, rev+1), `stale`, `approved`, `rejected`, `withdrawn` | `system` (all but `approved`); `person` (all but `stale`) |
| `stale` | `post_stale` | `drafted` (new rev), `withdrawn` | `system`, `person` |
| `approved` | `post_approved` | `scheduled`, `stale`, `withdrawn` | `system` (all); `person` (`scheduled`, `withdrawn`) |
| `scheduled` | `post_scheduled` | `scheduled` (reschedule), `stale`, `withdrawn` | `system` (`stale`, `withdrawn`); `person` (`scheduled`, `withdrawn`) |
| `rejected` | `post_rejected` | `drafted` (new rev), `withdrawn` (while a message of the post is or may be online) | `system` (on calendar change), `person` |
| `withdrawn` | `post_withdrawn` | `drafted` (new rev) | `person` |

Refused Post transitions:

- No `post_approved` from `stale`, `rejected`, `withdrawn`, or `scheduled`; approval is `person` only, never `system`
  or `worker`.
- No `post_scheduled` from `draft`, `stale`, `rejected`, or `withdrawn`; nothing schedules or publishes without approval.
- No `post_drafted` directly overwriting an `approved` or `scheduled` revision; it must become `stale` or `withdrawn`
  first, so edited text always gets a fresh approval. `edit` of a post that is online does both: `post_stale` with the reason
  "a person edits it", then the new draft; an approved or scheduled post that is not online stays refused.
- No `post_approved` when the source event has a cut bit set in `venue.calendar_content` (`cut_mask`) for any field
  used by that draft (see [content.md](content.md) §4); refused with `editorial.rejected` (`CUT_FIELD`).
- No `worker` event may change any Post state.

### Publication state table

| State | Entering event | Allowed next events | Actors |
|---|---|---|---|
| `due` | `pub_due` | `in_flight` (API/desk), `waits_person` (manual), `failed` (never sent) | `system` (API, `failed`), `worker` (claim), `person` (`failed`) |
| `in_flight` | `pub_in_flight` | `live`, `failed`, `unknown` | `system` (API, restart, lost, lease expiry), `worker` (result) |
| `live` | `pub_live` | `live` (`confirmed` 1 from read-back) | `system` (`watch`), `person` (link update) |
| `failed` | `pub_failed` | `due` (`retryable` 1 or absent confirmed), `waits_person` | `system` (`due` if `retryable` 1), `person` (`due`, `waits_person`) |
| `unknown` | `pub_unknown` | `live`, `failed`, `waits_person` | `system` (read-back or escalate by class), `person` (`live`, `failed`) |
| `waits_person` | `pub_waits_person` | `live`, `failed`, `due` (requeue) | `person` |

Refused Publication transitions:

- No `pub_due` unless the matching `(post_id, revision)` is in state `scheduled` (or explicit `person` retry from
  `failed` or `waits_person` while the post is not `withdrawn`).
- No `unknown -> due` and no `unknown -> in_flight`; next steps follow `outcome_class` ([channels.md](channels.md) §3):
  `listing` and `desk` read back before retry, while `record_only` and `neither` escalate to `pub_waits_person` (`manual`
  starts in `pub_waits_person`).
- No `live -> due`, `live -> in_flight`, `live -> failed`, or `live -> unknown`.
- No `in_flight -> due`; a call that may have left the host ends in `live`, `failed`, or `unknown`.
- No `worker` transition to `due`, `waits_person`, or any Post event. `systems/posting` (`assist`/`desk_jobs`) owns each
  desk **job** (`job_id`), its **claim**, its **lease** (`lease_seq`), its **result** (`live`, `failed`, `unknown`, or
  `stopped`), and its SHA-256 **evidence hashes** (frame blobs stay in `apps/desk`). On a `stopped` report, `desk_jobs`
  (`system`) emits `pub_waits_person` or `pub_failed`; on lease expiry, `desk_jobs` emits `pub_unknown` (`reason` 5).

## 4. Routing

Which calendar events produce drafts on which channels is state set by events, never compiled into code. Adding a
channel for a venue is emitting `editorial.channel_set` (runtime enable/disable), `editorial.channel_desc` (static
limits and `outcome_class`; 72 B fixed + 1..32 B tail, defined in [channels.md](channels.md) §1), and one or more
`editorial.route_set` entries. `editorial.channels` folds `editorial.channel_desc` and `editorial.channel_set`. No secret
or token appears in any record; credentials stay in the host secrets store (`docs/architecture.md` §9.6).

| Entry | Border | Fixed | Tail (max) | Total max |
|---|---|---|---|---|
| `editorial.channel_set` | external | 8 B | text (32 B) | 72 B |
| `editorial.route_set` | external | 16 B | none | 48 B |

`editorial.channel_set` (8 B fixed + up to 32 B channel label tail = 72 B max):

| Offset | Size | Field | Type | Notes |
|---|---|---|---|---|
| 0 | 1 | `channel` | `u8` | 1..16 |
| 1 | 1 | `mode` | `u8` | 1 API, 2 manual, 3 desk worker |
| 2 | 1 | `enabled` | `u8` | 0 disabled, 1 enabled |
| 3 | 1 | `lang_count` | `u8` | 1..4 default languages |
| 4 | 1 | `name_bytes` | `u8` | Tail part: 1..32 bytes (display name) |
| 5 | 3 | `reserved` | `u8[3]` | Zero |

`editorial.route_set` (16 B fixed, no tail = 48 B):

| Offset | Size | Field | Type | Notes |
|---|---|---|---|---|
| 0 | 4 | `lead_s` | `u32` | Seconds before `event_start_utc` (0 = on approval) |
| 4 | 2 | `route_id` | `u16` | 1..64 (slot key) |
| 6 | 1 | `channel` | `u8` | 1..16 |
| 7 | 1 | `brand` | `u8` | 0 any brand, 1..8 specific brand |
| 8 | 1 | `kind_mask` | `u8` | 0..15 (bit `k` matches calendar kind `k`) |
| 9 | 1 | `enabled` | `u8` | 0 disabled, 1 enabled |
| 10 | 2 | `lang` | `char[2]` | ISO 639-1 lowercase |
| 12 | 1 | `flags` | `u8` | Bit 0 `require_named`, 1 `extra_brands`, 2 `auto_schedule` |
| 13 | 3 | `reserved` | `u8[3]` | Zero |

`drafting` folds a local read-only copy of Venue's external calendar facts (`posting.venue`: `event_set`, `event_named`,
`event_slugged`, `brand_set`, `event_removed`, `event_series_set`, `series_set`, `series_removed`, plus
`calendar.event_content_set`, `calendar.event_tickets_set`, and `calendar.event_images_set` from [content.md](content.md))
together with `editorial.channels` (`channel_desc`, `channel_set`) and `editorial.route_set`. Disabling a route stops
new drafts and marks unapproved drafts `stale` with reason `channel_disabled`.

## 5. Identity

- **Post identity (`post_id`).** `post_id` is the first 16 bytes of `SHA-256(event_id || channel || lang)`. Two drafts
  for the same calendar event, channel, and language share one `post_id`. When the calendar event changes, `drafting`
  computes `source_hash` over the calendar and content fields that the channel's formatter reads (including
  `event_content_set`, `event_tickets_set`, and resolved image rows — `variant` and public `https://` `url` — from
  `event_images_set`, so a changed image address marks the post `stale`); if it differs from the current revision's
  `source_hash`, `drafting` emits `post_stale` for the old revision and `post_drafted` with `revision + 1` instead of
  adding a second post. An identical calendar re-import produces the same `source_hash` and emits nothing.
- **Approval binding.** `post_approved.content_hash` is `SHA-256(text || resolved_images[0..image_count) || lang)`,
  where each resolved image supplies its `variant` and public `https://` `url` from `calendar.event_images_set`
  ([content.md](content.md) §3). `schedule` and `publications` check that it matches the current revision before
  emitting `post_scheduled` or `pub_due`.
- **Publication idempotency key (`pub_id`).** `pub_id` is the first 16 bytes of
  `SHA-256(post_id || revision_le32 || channel)`. One approved revision on one channel has at most one `Publication`
  record. A duplicate tick, replay, or repeated schedule trigger finds the existing `pub_id` and emits nothing.
- **Wire idempotency.** `pub_id` prevents duplicate records across restarts and retries. When an API channel accepts a
  client idempotency key, the codec sends `pub_id` in hex. For each individual HTTP call, `outcall.go.seq` remains the
  transport-level key (`docs/architecture.md` §10).

## 6. Layout of `systems/posting`

System number 7 (after `venue` 1, `money` 2, `outside` 3, `front` 4, `trade` 5, `house` 6;
`EV_MAX_SYSTEMS = 16`). It uses 4 of the 5 subsystem slots (`EV_MAX_SUBSYSTEMS = 5`); inbound messages belong to a later
system of their own ([reading.md](reading.md)). Shared selector `posting.venue` folds Venue's external calendar and
content facts. Each of the five API channels also has one pure formatter (stateless C function in a library, event fields
to channel text) called by `drafting` or `<chan>_request`.

| Subsystem | Module | Folds | Emits |
|---|---|---|---|
| `editorial` (1) | `posts` | All six `post_*` events | Checked `post_*` events; `editorial.rejected` on bad transition |
| `editorial` (1) | `publications` | All six `pub_*` events, `channels`, reports | Checked `pub_*` events; `notify.raise` on `unknown`/`waits_person` |
| `editorial` (1) | `drafting` | `posting.venue`, `editorial.channels`, `route_set`, Post hashes | `post_drafted`, `post_stale`, `post_withdrawn` |
| `editorial` (1) | `schedule` | `post_approved`, `post_scheduled`, `stale`, `withdrawn`, tick | `post_scheduled`, `pub_due`, `clock.wake` |
| `editorial` (1) | `editorial_rules` | Routing, quiet days, cadence counts, restricted terms | `post_rejected` (system); verdicts for ask and schedule |
| `editorial` (1) | `posting_ask` | None (stateless) | Typed requests or `posting.answered` |
| `editorial` (1) | `posting_facts` | `mail.waiting_for_posting` (last summary) | None |
| `editorial` (1) | `posting_view` | None (reads selectors) | Reply rows for MCP tool `posting` via `call.reply` |
| `editorial` (1) | `declare.rows` | `endpoints.verdict`, `clock.tick` | `declare.row`, `clock.wake` |
| `editorial` (1) | `call.unwrap_7` | None (generic) | `call.asked` from routed `call.request_7` |
| `channels` (2) | `chan_sync` | `pub_due`, `outcall.done`, `channels.check_wanted`, `clock.tick` | `outcall.want`, `channels.ended`/`alert`, `clock.wake` |
| `channels` (2) | `<chan>_request` (×5) | Channel config | `outcall.request` from `outcall.go` (names secrets only) |
| `channels` (2) | `<chan>_parse` (×5) | Walk state for paged reads | `outcall.result` from `outcall.answered` |
| `channels` (2) | `outcall.queue` | `want`, `go`, `result`, `done`, tick, `io.blob_stored` | `outcall.go`, `outcall.done`, `clock.wake` |
| `channels` (2) | `chan_watch` | `pub_live`, `pub_failed`, `withdrawn`, `pub_due`, `channel_desc`, tick | `confirmed`/`gone`/`rejected_after`, wake |
| `assist` (4) | `manual` | `pub_due` (manual), `waits_person`, link submissions | Prepared pack events; reports to `publications` |
| `assist` (4) | `desk_jobs` | `pub_due` (desk), claims, leases (`lease_seq`), results, hashes, tick | Job events; lease expiry (`unknown`); reports; wake |

Instance counts per subsystem (limit `EV_MAX_INSTANCES = 20`): `editorial` 9, `channels` 16 (12 if `chan_sync` is one
shared module), `watch` 1, `assist` 2.

**When to split into a second system.** All planned modules fit under the 5-subsystem cap only because the five API
channels share one `channels` subsystem and one `outcall.queue` (max 8 services, 16 queued calls total). If each API
channel needs its own subsystem with its own `outcall.queue` (like `systems/outside`'s `icash`, `d1`, `viva`), five
channels alone consume the entire 5-subsystem cap. In that case, move the API channels to a second system
(`systems/posting_channels`, or add them to `systems/outside`) and keep `editorial`, `watch`, and `assist` in
`systems/posting`. Inbound messages are already scoped to their own later system ([reading.md](reading.md)).

## 7. Capacities

Sizes follow existing systems (`venue.calendar`: 512 events, 8 brands, 64 series; `house.cases`: up to 16,000 B text;
`outcall.queue`: 8 services, 16 queued calls).

| Resource | Cap | Basis | Past the cap |
|---|---|---|---|
| Posts (total) | 2,048 | 4× `venue.calendar` across channels | `editorial.rejected` (`FULL`) |
| Publications (total) | 4,096 | ~2 attempts or revisions per post | `editorial.rejected` (`FULL`) |
| Channels | 16 | `channel` u8 1..16 (5 API + manual + desk) | Layout check or `editorial.rejected` (`BAD_CHANNEL`) |
| Routing entries | 64 | Matches `venue.calendar` series cap | `editorial.rejected` (`FULL`) |
| Post text length | 8,192 B | Fits channel limits; below 65,504 B | Layout check or `editorial.rejected` (`TOO_LONG`) |
| Images per post | 4 | 4 × 32 B variant names in `post_drafted` fixed part | `editorial.rejected` (`TOO_MANY_IMAGES`); MCP error |
| Outgoing API calls | 16 | `outcall.queue` cap (8 services max) | `outcall.done` (`LIMITED`); `pub_due` waits for tick |
| Watch checks pending | 1,024 | Active upcoming live posts | Oldest confirmed evicted; new entry dropped |
| Desk jobs open | 64 | Low manual/browser throughput | `assist.rejected` (`FULL`); publication stays `due` |

MCP calls hitting any cap return a structured error naming the limit (`posts list is full`, `too many images (max 4)`,
`text exceeds 8192 bytes`) and write no partial state.

## 8. Open questions

1. **Shared `channels` subsystem vs second system.**
   - Options: (a) keep one `channels` subsystem (16 instances, 1 `outcall.queue` for 5 services); (b) split API channels
     into `systems/posting_channels` with one subsystem per channel; (c) add them as subsystems in `systems/outside` (not
     possible without raising its cap or dropping existing subsystems).
   - Recommendation: start with (a); split to (b) if `outcall.queue`'s 16-call cap or per-channel `clock.tick` isolation
     becomes a bottleneck.
2. **Image references per post.**
   - Options: (a) 4 image variant names (`4 × 32 B`) in `post_drafted`'s fixed part (224 B total, atomic single event),
     resolved against `calendar.event_images_set` (`content.md` §3); (b) a separate `editorial.post_media_set` entry with
     a `records` tail allowing up to 10 images (or 16 to match `content.md`).
   - Recommendation: (a) for the first version (at most 4 images, no blobs); albums of up to 10 stay open for a later
     `post_media_set` entry.
3. **Externally removed live posts.**
   - Options: (a) keep Publication's 6 fixed states and record removals in `channels.gone` (plus `withdrawn` on the Post
     if a person acts); (b) add a 7th Publication state `removed`.
   - Recommendation: (a) to keep the fixed state machine minimal; revisit after the first channel watch runs in
     production.
4. **Re-posting a `live` or `withdrawn` event intentionally.**
   - Options: (a) bump Post `revision` via a new `post_drafted` (which naturally produces a new `pub_id`); (b) add a
     `generation` byte to `pub_id` so one revision can be posted twice.
   - Recommendation: (a); every new outside announcement should carry a fresh revision and fresh approval.
5. **What triggers `post_stale` on a calendar edit.**
   - Settled with §5: `source_hash` covers only the calendar and content fields that the channel's formatter reads
     (including resolved image addresses), so internal flag tweaks do not invalidate approved posts unnecessarily.
6. **Language selection and fallback.**
   - Options: (a) each route names one explicit `lang` (`char[2]`); (b) routes carry a fallback chain if translated
     text is missing.
   - Recommendation: (a); one route per `(brand, kind, channel, lang)` keeps identity and approval unambiguous.
7. **Auto-scheduling on approval.**
   - Options: (a) `schedule` always emits `post_scheduled` on the next step after `post_approved` when `auto_schedule`
     is set on the route; (b) `post_approved` carries an optional `due_utc` directly.
   - Recommendation: (a), keeping approval (`person`) separate from timing policy (`schedule` and `rules`).
8. **Placement of inbound messages.**
   - Settled in [reading.md](reading.md): inbound messages belong to a later system of their own, and no subsystem slot
     of `systems/posting` is reserved for them.
9. **`chan_sync` cardinality.**
   - Options: (a) one `chan_sync` module instantiated 5 times (16 instances in `channels`); (b) one `chan_sync` module
     handling all 5 channels via a channel table (12 instances).
   - Recommendation: (a), matching "one reactor per channel" and isolating each channel's per-instance state and wakes.
10. **System number.**
    - Options: (a) assign system 7 now; (b) assign the next free number when the first catalog PR merges.
    - Recommendation: (b), reserving `systems/posting` in `docs/architecture.md` without locking the slot prematurely.

## Built so far and open gaps


- §2: `posting.answered` MCP reply envelope is not built (`systems/posting/editorial/catalog`).
- §3/§8: `pub_marks` marks a live publication `gone` from `channels.gone` (the publication stays `live` with its
  `remote_id` and address), refuses every later due path, and keeps the mark on a later `channels.confirmed`; the
  `post_gone` alert is raised once and closes when a person withdraws the post (`systems/posting/editorial/pub_marks`,
  `posting_alerts`).
- §7: `where` prints live addresses, `watch=unwatched (channel cannot be asked)`, `gone=1 gone_utc=...` and plain
  wait reasons; the `posting` action `status` prints each channel's mode, switch, halt reason, last success time and
  far-side id, and last failure time, class and reason (`posting_view`, `chan_setup`, `chan_sync`).
- §2: `editorial.post_missed` and `editorial.missed_limit_set` exist (default 21,600 s, bounds 60..604,800 s)
  (`systems/posting/editorial/schedule`). `post_missed` is also told for a post that was handed over and then refused as too
  late at sending; `posting_alerts` and `posting_content` fold it, and a person may schedule the post again.
- §4: `drafting` and shared selector `posting.content` are built; `editorial.route_set` is folded by
  `posting_content` (`systems/posting/editorial/drafting`, `systems/posting/shared/posting_content`).
- §6: `posting_system` wires `editorial`, `channels`, and `assist`, including `outcall.queue`, `posting_ask`,
  `posting_alerts`, `posting_view`, `declare.rows`, and `call.unwrap_7`; `chan_watch` lives in `channels`
  (`systems/posting/system`, `systems/posting/channels/chan_watch`).
- §6: `apps/club` links `posting_system` and serves the MCP tool `posting`, including `alerts`, `waiting_all`,
  and `clear` (`systems/posting/system`).
- §6: `waiting_all` shows an active owner a `messages` group from `mail.waiting_for_posting`; other callers see no line.
- §7: posting keeps its own bounded open-alert list (`posting_alerts`, cap 512) with `alerts` and `waiting_all`;
  a desk stop is one open alert per encoded `(site_id, reason)` subject (site from `assist.desk_site_set`,
  defaulting to the channel), shown in `where` with site and reason, listed per site in `waiting_all` as
  `needs_person` lines, and closed only by approver `clear` emitting `editorial.desk_cleared`; `notify.raise`
  `0x0B01` alerts at 80%/95% capacity are not emitted (`systems/posting/editorial`,
  `systems/posting/channels/chan_watch`).
- §6: live-post follow records are the appended `editorial.pub_follow_op` (64 B fixed + 128 B remote-id tail),
  `editorial.pub_follow_alert` (56 B), and `editorial.pub_follow_closed` (40 B) entries; `pub_follow` keeps up to
  4,096 actions and 4,096 marks and `where` prints the follow state (`systems/posting/editorial/catalog`,
  `systems/posting/editorial/pub_follow`, `systems/posting/editorial/posting_view`).
