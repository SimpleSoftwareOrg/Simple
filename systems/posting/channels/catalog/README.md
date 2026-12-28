# posting.channels catalog

The catalog of the `channels` subsystem of `systems/posting` (scope 2, kinds from 8192).
It defines the channel reactor's own events, lists the `clock`, `outcall`, `io`, `call`, and `declare` library catalogs,
and fixes the codec contract shared by every API channel codec (`<chan>_request` and `<chan>_parse`).

Design sources: [docs/posting/publish.md](../../../../docs/posting/publish.md),
[docs/posting/channels.md](../../../../docs/posting/channels.md), and
[docs/posting/records.md](../../../../docs/posting/records.md).

## Entries

| Index | Kind | Entry | Fixed (B) | Tail (max B) | Head + max (B) |
|---:|---:|---|---:|---:|---:|
| 0 | 8192 | `channels.switch_set` | 8 | none | 40 |
| 1 | 8193 | `channels.started` | 32 | none | 64 |
| 2 | 8194 | `channels.ended` | 40 | text 128 | 200 |
| 3 | 8195 | `channels.check_wanted` | 24 | none | 56 |
| 4 | 8196 | `channels.check_result` | 24 | text 128 | 184 |
| 5 | 8197 | `channels.alert` | 32 | none | 64 |
| 6 | 8198 | `clock.tick` | library | - | - |
| 7 | 8199 | `clock.wake` | library | - | - |
| 8 | 8200 | `outcall.want` | library | - | - |
| 9 | 8201 | `outcall.go` | library | - | - |
| 10 | 8202 | `outcall.result` | library | - | - |
| 11 | 8203 | `outcall.done` | library | - | - |
| 12 | 8204 | `outcall.request` | library | - | - |
| 13 | 8205 | `outcall.answered` | library | - | - |
| 14 | 8206 | `channels.watch_config` | 16 | none | 48 |
| 15 | 8207 | `channels.watch_started` | 32 | none | 64 |
| 16 | 8208 | `channels.confirmed` | 32 | text 128 | 192 |
| 17 | 8209 | `channels.gone` | 32 | none | 64 |
| 18 | 8210 | `channels.rejected_after` | 32 | text 128 | 192 |
| 19 | 8211 | `channels.watch_until_set` | 32 | none | 64 |
| 20 | 8212 | `channels.refusal_text` | 32 | text 128 | 192 |
| 21 | 8213 | `io.blob_stored` | library | - | - |
| 22 | 8214 | `call.asked` | library | - | - |
| 23 | 8215 | `call.reply` | library | - | - |
| 24 | 8216 | `declare.row` | library | - | - |
| 25 | 8217 | `channels.setup_audited` | 56 | none | 88 |
| 26 | 8218 | `channels.address` | 24 | text 512 | 568 |
| 27 | 8219 | `channels.carousel_item_ready` | 24 | text 31 | 87 |
| 28 | 8220 | `channels.quota_read` | 24 | none | 56 |
| 29 | 8221 | `channels.quota_failed` | 16 | none | 48 |
| 30 | 8222 | `outcall.request_headers` | library | - | - |
| 31 | 8223 | `outcall.answered_headers` | library | - | - |
| 32 | 8224 | `channels.story_refused` | 24 | none | 56 |
| 33 | 8225 | `channels.key_changed` | 32 | none | 64 |
| 34 | 8226 | `channels.key_page` | 8 | text 256 | 296 |
| 35 | 8227 | `channels.notice_ended` | 24 | none | 40 |
| 36 | 8228 | `channels.picture_wanted` | 32 | none | 48 |
| 37 | 8229 | `channels.picture_said` | 24 | none | 40 |
| 38 | 8230 | `channels.switch_asked` | 40 | none | 56 |
| 39 | 8231 | `channels.store_seen` | 176 | none | 192 |

All entries are `EV_EXTERNAL` and `EV_CONSUMED`.
Entry 33 (`channels.key_changed`) says what happened to one key of an outside service, never its value: fixed 32 B (`at_utc` i64,
`change` u32 at 8, `person` u32 at 12, `fingerprint[8]` at 16, `key` u8 1..32 at 24, `action` u8 1..6 at 25, `is_set` u8, `has_previous`
u8, `reserved[4]`). Actions: 1 set, 2 previous value brought back, 3 removed, 4 renewed by the server, 5 found at start, 6 missing at
start. `channels_key_changed_valid` refuses values that do not fit together: a fingerprint without `is_set`, a removal that is set, a
person's action without a person, a change number of 0 (or, for action 6, any other number). A driver checks before it pushes.
Entry 35 (`channels.notice_ended`) says how one message to the staff chat ended: its number, the HTTP status, a result (1 arrived,
2 not sent, 3 unsure) and why (0..15, `channels_notices.h`). `stopped` 1 says that the messages switched themselves off with it. It carries no text; `new_chat_id`
is the number that the service names when the group has moved (else 0), for the owner to look at and set. Service 6 and operation 16 belong to it.

Entry 36 (`channels.picture_wanted`) asks whether the pictures of one publication were replaced since `since_utc`; entry 37
(`channels.picture_said`) is the answer for the whole set: 1 same, 2 replaced, 3 missing, 4 silent. Neither carries an address.
Service 7 and operation 17 belong to them.

Entry 38 (`channels.switch_asked`) is the wish of an owner to switch a channel on: the call to answer, the person, the first line of the
list to show and the code that the call gave (`has_code` 0: none; a code of another length is stored as zeros). It switches nothing on.
`editorial` answers the call or writes `editorial.switch_agreed`. A `channels.switch_set` with person 4294967295
(`CHANNELS_SWITCH_BY_THE_SETTINGS`) switched a channel off because it was disabled or given to people or the desk.

Entry 39 (`channels.store_seen`) is the whole picture of the key store as its driver last saw it, and replaces the one before: `at_utc`
i64, `state` u8 (1 open, 2 locked, 3 gives no answer, 4 refuses our sign-in), `reserved[7]`, `held` u8[32] (place = key number - 1:
0 not known, 1 there, 2 missing, 3 there but not usable, 4 the store refuses us this one) and `version` u32[32] (goes up when a person
replaces the key). It never carries a value. Unless the store is open every `held` is 0 (`channels_store_seen_valid`). Without a store it never comes.

Entry 34 (`channels.key_page`) carries the address of the page where keys are entered, 0..256 bytes of 0x21..0x7E
(`channels_key_page_valid`); an empty address means that the page is off.
`channels.watch_config` sets the watch schedule bounds: `first_delay_s` (60..86,400), `repeat_s` (300..604,800), and `watch_days` (1..90).
`channels.watch_started` locks `operation` to `CHANNELS_OP_CHECK` (4) so watch checks stay distinct from `chan_sync`'s `channels.started`.
`channels.confirmed` and `channels.rejected_after` carry `remote_id` in the text tail.
`channels.gone` records a live post that answered cleanly absent twice in a row.
`channels.watch_until_set` lets a composition root supply a per-publication watch end timestamp.
`channels.switch_set` starts off (`0`) for every channel until a person (`person >= 1`) turns it on.
`channels.ended` carries `remote_id` (or step-1 container id) in the text tail.
Because `channels` may not depend on `editorial` module code, `editorial.publications` turns
`channels.ended` and `channels.check_result` into `editorial.pub_*` facts when the composition root is built.
A composition root that wires `outcall.queue` with `lib/drv/https` appends `io.blob_stored` to its subsystem catalog.
Entry 20 (`channels.refusal_text`) carries up to 128 sanitized UTF-8 bytes (control bytes replaced with spaces) of a
far side's refusal text for a person. Because `outcall.done` carries only 48 bytes in `done_arg`, a parse module emits
`channels.refusal_text` directly before `outcall.result` on a refusal; `publications` folds it (not `chan_sync`) so
`editorial.pub_failed.error` carries the text for a person. Pure parse modules never hold secret bytes; `lib/drv/https`
blocks echoed secrets before `outcall.answered` by emitting `HTTPS_BAD_ANSWER` with an empty body.
Entry 21 (`io.blob_stored`) comes from `lib/mod/io/catalog` so `outcall.queue` can run in `posting_system`.
Entry 26 (`channels.address`) carries a post address from a codec parse to `editorial.publications`: 24 B fixed
(`pub_id[16]`, `url_bytes` u16 at 16, `channel` u8 at 18, `reserved[5]` at 19) plus a UTF-8 URL tail of 1..512 B.
A codec emits it before `outcall.result` only when the answer holds an address that starts with `https://`, has no
credential in the authority, has no query parameter whose name looks like a token or secret, has printable ASCII bytes
and fits 512 B. An invalid or oversized address is dropped, so the publication stays live with an empty address.
`channels_address_valid` implements that rule. `editorial.publications` keeps the last 32 pending addresses by
`(pub_id, channel)`, replacing an older entry for the same publication and evicting the oldest slot past capacity.
Entry 27 (`channels.carousel_item_ready`) records one finished carousel item container: fixed 24 B
(`pub_id[16]`, `channel` u8 1..16, `slot` u8 1..4, `container_id_bytes` u16 at 18 range 1..31, `total` u8 2..4,
`reserved[3]`) plus the container id as a UTF-8 text tail of 1..31 bytes. `slot` is 1-based and never exceeds
`total`; the tail is the item's own id, never a packed record.
Entry 28 (`channels.quota_read`) records one successful publishing-limit reading: fixed 24 B
(`used` u32, `total` u32, `read_utc` i64 at 8, `channel` u8 1..16, `reserved[7]`), no tail.
Entry 29 (`channels.quota_failed`) records one failed quota check: fixed 16 B
(`channel` u8 1..16, `result` u8 2..7, `reserved[2]`, `wait_s` u32 at 4 range 0..3600,
`outcall_outcome` u8 0..10, `reserved_tail[7]`), no tail.
`channels.ended` keeps its original 40 B layout and only ever carries a remote id or step-1 container id in its
text tail; new carousel and quota facts use entries 27..29 instead.
Entries 30 and 31 list the header-carrying outcall pair (`outcall.request_headers` and
`outcall.answered_headers`) so a channel codec can send custom request headers through `lib/drv/https`.
Entry 32 (`channels.story_refused`) records one local story refusal: fixed 24 B (`pub_id[16]`, `channel` u8 1..16,
`reason` u8 1..2 where 1 = no image and 2 = many images, `reserved[6]`), no tail. `chan_sync` emits it after
`channels.ended` when a codec returns `CHANNELS_REFUSE_STORY_NO_IMAGE` or `CHANNELS_REFUSE_STORY_MANY_IMAGES` with
`NOT_SENT`, and `editorial.posting_alerts` folds it into `pub_attention` reasons 7 and 8; far-side error codes alone
do not raise it.

## Codec contract

Every API channel uses only the existing fields of `lib/mod/outcall/catalog/outcall_catalog.h`.
No channel codec adds a channel-specific copy of `outcall.*`.

### Service numbers

Channel descriptors store `service` in `editorial.channel_desc.service` (0 non-API, 1..8 `outcall.queue`).
The default slot assignment matches the row order in `docs/posting/channels.md` §2:

| Channel slot | `CHANNELS_SERVICE_*` | Kind |
|---:|---:|---|
| 1 | 1 (`BOT`) | Messaging bot (`record_only`, 1-step) |
| 2 | 2 (`BROADCAST`) | Broadcast (`record_only`, 1-step) |
| 3 | 3 (`BUSINESS`) | Business profile (`listing`, 1-step) |
| 4 | 4 (`SOCIAL_FEED`) | Social page feed (`listing`, 1-step) |
| 5 | 5 (`PHOTO_NET`) | Photo network (`listing`, `TWO_STEP`) |
| 6 | 0 (`NONE`) | Manual channel (non-API) |
| 7 | 0 (`NONE`) | Desk channel (non-API) |
| 8..16 | 6..8 or 0 | Future API channels or non-API |

`channels_service_of_slot` returns 1..5 for slots 1..5 and 0 otherwise.
Generic modules read `service` from the folded descriptor and never compare channel numbers.

### Operation codes

| Value | Name | Purpose |
|---:|---|---|
| 0 | `CHANNELS_OP_NONE` | Unused / empty |
| 1 | `CHANNELS_OP_SEND` | Send post (or create container on step 1 of `TWO_STEP`) |
| 2 | `CHANNELS_OP_EDIT` | Edit an already-live post |
| 3 | `CHANNELS_OP_DELETE` | Delete an already-live post |
| 4 | `CHANNELS_OP_CHECK` | Check by listing whether a post or container exists |
| 5 | `CHANNELS_OP_TOKEN_REFRESH` | Fetch or refresh a channel token; `ended.wait_s` of a `REFRESHED` is its life, at most 3,600 s |
| 6 | `CHANNELS_OP_PUBLISH_STEP` | Second step of a `TWO_STEP` channel (publish container) |

### What `outcall.want` and `outcall.go` carry

`chan_sync` fills `outcall.want`:
- `call`: reactor call number (1..`UINT32_MAX`, wraps to 1).
- `service`: descriptor's `service` (1..8).
- `operation`: one of `CHANNELS_OP_SEND`..`CHANNELS_OP_PUBLISH_STEP` (1..6).
- `budget_ms`: 0 (default 10 s) or up to 15,000 ms.
- `attempts_max`: always 1 so `chan_sync` owns retries and check-before-repeat policy.
- `arg[56]`: a packed `channels_call_arg`:

| Offset | Size | Field | Meaning |
|---:|---:|---|---|
| 0 | 16 | `pub_id` | Publication idempotency key (send hex when API accepts client key) |
| 16 | 4 | `revision` | Post revision (0 if unused) |
| 20 | 2 | `attempt` | Attempt number (1..100) |
| 22 | 1 | `channel` | Channel number (1..16) |
| 23 | 1 | `step` | 0 single, 1 container, 2 publish |
| 24 | 1 | `ref_bytes` | Bytes used in `ref` (0..31) |
| 25 | 31 | `ref` | Container id for step 2, or short remote id for edit/delete/check |

`outcall.queue` copies `call`, `service`, `operation`, `budget_ms`, `attempt`, and `arg` unchanged into `outcall.go`
along with `starts`, `start_by_us`, and `deadline_us`.
`<chan>_request` reads `outcall.go.arg` via `memcpy` into `channels_call_arg` and names secret templates only.

### What `<chan>_parse` puts into `outcall.result`

`outcall.done` does not carry `exchanged`, so `<chan>_parse` copies the driver's `exchanged` flag into
`done_arg.flags` using `CHANNELS_DONE_FLAG_EXCHANGED` (1) or `CHANNELS_DONE_FLAG_NOT_SENT` (2).
`done_arg[48]` is a packed `channels_done_arg`:

| Offset | Size | Field | Meaning |
|---:|---:|---|---|
| 0 | 4 | `expires_in_s` | Token lifetime for `TOKEN_REFRESH` (0 otherwise) |
| 4 | 4 | `error_code` | Optional far-side numeric error code (0 if none) |
| 8 | 1 | `flags` | Bit 0 `EXCHANGED` (1), bit 1 `NOT_SENT` (2), bit 2 `CAPTURED` (4), bit 3 `REFRESH` (8) |
| 9 | 1 | `check_verdict` | 0 none, 1 `PRESENT`, 2 `ABSENT`, 3 `UNSURE`, 4 `REJECTED_AFTER` |
| 10 | 1 | `remote_id_bytes` | Bytes used in `remote_id` (0..36) |
| 11 | 1 | `reserved` | Zero |
| 12 | 36 | `remote_id` | Remote post id, step-1 container id, or matched id from check |

Outcome mapping that lets `chan_sync` classify every answer without knowing the channel:

| Case | `outcome` | `http_status` | `retry_after_s` | `exchanged` / `done_arg.flags` | Other fields |
|---|---|---|---|---|---|
| Success with remote id | `OK` (0) | 2xx | 0 | 1 / `EXCHANGED` | `remote_id_bytes`, `remote_id` |
| `TWO_STEP` step 1 ok | `OK` (0) | 2xx | 0 | 1 / `EXCHANGED` | container id in `remote_id` (1..31 B) |
| `CHECK` verdict | `OK` (0) | 2xx | 0 | 1 / `EXCHANGED` | `check_verdict` 1/2/3; id if `PRESENT` |
| `TOKEN_REFRESH` ok | `OK` (0) | 2xx | 0 | 1 / `EXCHANGED | CAPTURED` | `expires_in_s` |
| Two-step container ok | `OK` (0) | 2xx | 0 | 1 / `EXCHANGED` | `remote_id` container id; `expires_in_s` image count 0..4 |
| Quota check ok | `OK` (0) | 2xx | 0 | 1 / `EXCHANGED` | `error_code` used, `expires_in_s` total, zero `remote_id` |
| Rate limited | `LIMITED` (7) | 429 or 2xx | 0..3600 | 1 / `EXCHANGED` | wait clamped to 360..3600 s |
| Content refused | `REFUSED` (1) or `TOO_LARGE` (5) | 4xx | 0 | 1 / `EXCHANGED` (or 0 / `NOT_SENT` local build) | optional `error_code` |
| Credential refused | `UNAUTHORIZED` (6) | 401/403 | 0 | 1 / `EXCHANGED` plus `REFRESH` 8 when codec 401 | optional `error_code` |
| Missing secret | `NOT_CONFIGURED` (8) | 0 | 0 | 0 / `NOT_SENT` | halts channel |
| Far side down (pre-send) | `UNREACHABLE` (2) or `TIMEOUT` (3) | 0 | 0 | 0 / `NOT_SENT` | retryable |
| Far side down (5xx/post-send) | `TIMEOUT` (3) or `UNKNOWN` (9) | 5xx or 0 | 0..3600 | 1 / `EXCHANGED` | treated as unknown |
| Bad answer / echo hit | `BAD_ANSWER` (4) | status | 0 | 1 / `EXCHANGED` (or zeroed on echo hit) | treated as unknown |

## Result, refusal, and alert codes

Pre-call refusal codes in `channels_done_arg.error_code` (`OUTCALL_OUTCOME_REFUSED` or `TOO_LARGE`, `exchanged = 0`,
`http_status = 0`, `flags = CHANNELS_DONE_FLAG_NOT_SENT`):
0 `CHANNELS_REFUSE_NONE`, 1 `CHANNELS_REFUSE_UNSUPPORTED_OP`, 2 `CHANNELS_REFUSE_CONTENT_MISSING`,
3 `CHANNELS_REFUSE_OVER_LIMIT`, 4 `CHANNELS_REFUSE_BAD_ROUTE`, 5 `CHANNELS_REFUSE_STORY_NO_IMAGE`,
6 `CHANNELS_REFUSE_STORY_MANY_IMAGES`.

`channels_sanitize_refusal` copies up to 128 bytes on a UTF-8 boundary, replacing control bytes (`< 0x20`, `0x7F`)
with spaces.
`CHANNELS_DONE_FLAG_REFRESH` (8) tells `chan_sync` that the channel codec supports one refresh exchange after
this unauthorized answer; `gbp` sets it on HTTP 401 or `UNAUTHENTICATED`, never on 403 or `PERMISSION_DENIED`.

`channels.ended.result`:
1 `LIVE`, 2 `RETRY`, 3 `RATE_LIMITED`, 4 `QUEUE_BUSY`, 5 `CONTENT_REFUSED`,
6 `AUTH_REFUSED`, 7 `UNKNOWN`, 8 `CONTAINER_READY`, 9 `REFRESHED`.

`channels.ended.reason` and `channels.check_wanted.reason` match `editorial.pub_unknown.reason`:
0 `NONE`, 1 `RESTART`, 2 `LOST`, 3 `TIMEOUT`, 4 `BAD_ANSWER`, 5 `LEASE_EXPIRED`.

`channels.alert.reason`:
1 `AUTH_EXPIRED`, 2 `NOT_CONFIGURED`, 3 `REPEATED_FAILURE`, 4 `UNKNOWN_GAVE_UP`, 5 `POST_GONE`, 6 `REJECTED_AFTER`,
7 `LOOK_FAILED` (no `pub_id`: the live posts of the channel could not be looked at, `failure_count` looks in a row),
8 `NOT_SEEN` (no look has seen this live post online yet, near its event or 48 hours after it was sent).
`UNKNOWN_GAVE_UP` carries in `failure_count` how many looks could not settle the lost send: 0 without looks and in older logs.

## Limits and failure cases

- Every struct is fixed-width, naturally aligned, and explicitly padded with zero `reserved` bytes.
- `channels_call_arg` is 56 bytes (`OUTCALL_ARG_BYTES`); `channels_done_arg` is 48 bytes (`OUTCALL_DONE_ARG_BYTES`).
- Step-1 container ids passed back in `channels_call_arg.ref` are capped at 31 bytes; larger or empty values fail safe to unknown.
- `channels.lock` is generated by `python3 -I -B tools/evlock.py write systems/posting/channels/catalog`.
- No secret, credential, token or account id appears in any entry; a hostname appears only in the address of `channels.key_page`.
