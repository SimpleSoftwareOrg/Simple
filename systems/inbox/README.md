# systems/inbox

`systems/inbox` holds inbound message and thread records as a separate system from `systems/posting`.
Inbound text is untrusted input and personal data. Message text, display names, and credentials never enter any event,
state slot, or selector. Every message refers to its text only by a 32-byte SHA-256 hash and a byte count.

Design source: [docs/posting/reading.md](../../docs/posting/reading.md).

## Numbering and subsystems

System number 8 (after `venue` 1, `money` 2, `outside` 3, `front` 4, `trade` 5, `house` 6, and `posting` 7).

Tool row counts are counted from `mail_inbox_rows` (19 rows) and `sources_submit_rows` (6 rows).

| Package | Slot | Entries | Tool rows | Role |
|---|---|---:|---:|---|
| `foreign` | foreign (15) | 7 | 0 | Foreign catalog `inbox.foreign`: `call.request_8`, `endpoints.verdict`, five Venue `people.*` facts, lock, test |
| `mail/catalog` | `mail` (1) | 61 | 19 | Catalog `inbox.mail`, libraries `clock`, `call`, `declare`, `io`, lock, tests |
| `mail/messages` | `mail` | - | 0 | Pure state: messages, threads, retention sweep, eviction, link clearing, selectors; fuzz target |
| `mail/replies` | `mail` | - | 0 | Pure state: reply drafts, approvals, answer windows, outcomes, retention, disclosure; fuzz target |
| `mail/inbox_view` | `mail` | - | 0 | Pure state/view: roles, grants, erased tombstones, split audit, inline and blob answers; fuzz target |
| `mail/inbox_ask` | `mail` | - | 11 | Pure tool handler, rows 0..10 (`inbox_waiting` through `inbox_audit`), zero oracle, audit; fuzz target |
| `mail/inbox_setup` | `mail` | - | 6 | Pure owner tool handler, rows 11..16 (`inbox_settings` through `inbox_erase_thread`), audit; fuzz target |
| `mail/mail_link` | `mail` | - | 2 | Pure owner tools, rows 17..18 (`inbox_link_thread_person`, `inbox_unlink_thread_person`), audit; fuzz |
| `mail/mail_actor` | `mail` | - | 0 | Pure outbound gatekeeper: re-checks approved replies, emits send wanted/cancel/refused or unsupported; fuzz |
| `mail/mail_bridge` | `mail` | - | 0 | Pure bridge between mail and sources events, with a 32-entry window ring |
| `mail/waiting_summary` | `mail` | - | 0 | Pure waiting message count, oldest arrival, and pending reply count emitter; fuzz target |
| `sources/catalog` | `sources` (2) | 50 | 6 | Catalog `inbox.sources`, libraries `clock`, `io`, `outcall`, `call`, `declare`, `hooks`, lock, tests |
| `sources/telegram_in` | `sources` | - | 0 | Pure Telegram Bot API polling, request codec, streaming JSON parser; fuzz target |
| `sources/telegram_send` | `sources` | - | 0 | Pure Telegram Bot API reply sender using `outcall.request_blobs`, answer parser; fuzz target |
| `sources/reviews_in` | `sources` | - | 0 | Pure business profile review polling with token refresh, parser; fuzz target |
| `sources/reviews_send` | `sources` | - | 0 | Pure review reply sender using `outcall.request_blobs`, answer parser; fuzz target |
| `sources/reviews_shared` | `sources` | - | 0 | Stateless review path-segment, name-id and star-rating helpers; test |
| `sources/hooks_in` | `sources` | - | 0 | Pure Page and Instagram webhook body parser, blob-fed, recipient blobs; fuzz target |
| `sources/hooks_send` | `sources` | - | 0 | Pure Page and Instagram comment/message reply sender using `outcall.request_blobs`; fuzz target |
| `sources/submit_ask` | `sources` | - | 2 | Pure tool handler, rows 0..1 (`inbox_submit`, `inbox_known`), digest checks, dedup ring, rate limit; fuzz |
| `sources/sources_setup` | `sources` | - | 4 | Pure owner tool handler, rows 2..5 (`inbox_source_settings`, `inbox_source_set`, caller add/remove); fuzz |
| `system` | root | - | 0 | Composition root `inbox_system`, `inbox_blob_fate`, end-to-end system tests |

The `mail` subsystem has 11 instances and the `sources` subsystem has 11 instances. Each subsystem also instantiates
`declare.rows` (19 rows at `{8, 1}` and 6 rows at `{8, 2}`), `call.unwrap_8`, and `outcall.queue` (in `sources` only,
with `outcall.blobs.system = 8`).

## Routes and host links

No `ev_route` starts or ends in `inbox_system`, and the host forwards no cross-subsystem pair.
`mail.bridge` bridges the two subsystems inside one system step:

- `sources.message_ready` becomes `mail.receive_message`; `sources.recipient_blob` and
  `sources.recipient_blob_long` become `mail.recipient_blob` and `mail.recipient_blob_long`.
- `mail.send_wanted`, `mail.send_wanted_long`, `mail.send_wanted_page`, and `mail.send_cancel` become
  `sources.send_wanted`, `sources.send_wanted_long`, `sources.send_wanted_page`, and `sources.send_cancel`.
- `sources.send_ended` becomes `mail.send_ended`.
- `mail.bridge` folds `sources.message_window` into a 32-entry pending ring and emits `mail.receive_window` when the
  matching `mail.message_received` arrives. `mail.io.blob_stored` is handled as a no-op.

`inbox_system` declares 39 inputs (counted from `inbox_inputs` in `systems/inbox/system/inbox_system.c`) and
24 outlets (counted from `inbox_outlets` in the same file). A bare module name is a package of this system; `senders`
means `telegram_send`, `reviews_send`, and `hooks_send`.

### Declared outlets (24)

| Outlet | Producer | Consumer |
|---|---|---|
| `sources.outcall.request` | `telegram_in`, `reviews_in` | HTTPS driver (`ROOT_DRIVER_HTTPS`, reply `sources.outcall.answered`) |
| `sources.clock.wake` | `outcall.queue`, `telegram_in`, `reviews_in`, `senders`, `sources_setup` | clock driver |
| `sources.message_ready` | `telegram_in`, `reviews_in`, `hooks_in`, `submit_ask` | `mail.bridge` maps to `mail.receive_message`; outlet (club drops) |
| `sources.poll_started` | `telegram_in`, `reviews_in` | host or application route (club drops) |
| `sources.poll_ended` | `telegram_in`, `reviews_in` | host or application route (club drops) |
| `sources.text_span` | `telegram_in`, `reviews_in`, `hooks_in` | host or future per-text slicer (club drops) |
| `sources.review_seen` | `reviews_in` | host or future slicer (club drops) |
| `mail.reply_ready` | `replies` | `mail.actor` handler; outlet (club drops) |
| `sources.submit_answered` | `submit_ask` | no in-system consumer; outlet (club drops) |
| `sources.message_window` | `hooks_in` | `mail.bridge` fold, later `mail.receive_window`; outlet (club drops) |
| `mail.io.blob_part` | `inbox_view` | blob driver (`ROOT_DRIVER_BLOBS`, reply `mail.io.blob_stored`) |
| `mail.io.blob_close` | `inbox_view` | blob driver (reply `mail.io.blob_stored`) |
| `mail.clock.wake` | no module emits it | clock driver (club binds the declared outlet) |
| `mail.send_wanted` | `mail.actor` | `mail.bridge` maps to `sources.send_wanted`; outlet (club drops) |
| `mail.send_cancel` | `mail.actor` | `mail.bridge` maps to `sources.send_cancel`; outlet (club drops) |
| `mail.send_refused` | `mail.actor` | `mail.actor` fold; outlet (club drops) |
| `mail.reply_unsupported` | `mail.actor` | `replies` fold and `mail.actor` fold; outlet (club drops) |
| `sources.recipient_blob` | `telegram_in` | `mail.bridge` maps to `mail.recipient_blob`; outlet (club drops) |
| `sources.send_ended` | `senders` | `mail.bridge` maps to `mail.send_ended`, `senders` fold; outlet (club drops) |
| `sources.outcall.request_blobs` | `senders` | HTTPS driver (`ROOT_DRIVER_HTTPS`, reply `sources.outcall.answered_blobs`) |
| `sources.recipient_blob_long` | `reviews_in`, `hooks_in` | `mail.bridge` maps to `mail.recipient_blob_long`; outlet (club drops) |
| `mail.send_wanted_long` | `mail.actor` | `mail.bridge` maps to `sources.send_wanted_long`; outlet (club drops) |
| `mail.send_wanted_page` | `mail.actor` | `mail.bridge` maps to `sources.send_wanted_page`; outlet (club drops) |
| `mail.waiting_summary` | `waiting_summary` | host or application route (club drops) |

### Declared inputs (39)

| Input | Producer | Consumer |
|---|---|---|
| `mail.receive_message` | `mail.bridge` from `sources.message_ready`, or host | `mail.messages` handler/fold, `replies` fold |
| `mail.mark_seen` | `inbox_ask` (seen tool), host | `mail.messages` handler/fold |
| `mail.mark_answered` | `replies` (on sent or resolved sent), host | `mail.messages` handler/fold |
| `mail.mark_dropped` | `inbox_ask` (dismiss tool), host | `mail.messages` handler/fold |
| `mail.set_retention` | host or person | `mail.messages` handler/fold |
| `mail.clock.tick` | clock driver | `mail.messages`, `replies`, `waiting_summary` |
| `mail.reply_draft` | `inbox_ask` (draft tools), host | `replies` handler/fold |
| `mail.reply_edit` | host or person | `replies` handler/fold |
| `mail.reply_rewrite` | `inbox_ask`, host | `replies` handler/fold |
| `mail.reply_approve` | `inbox_ask`, host | `replies` handler/fold |
| `mail.reply_withdraw` | `inbox_ask`, host | `replies` handler/fold |
| `mail.reply_resolve_unknown` | `inbox_ask`, host | `replies` handler/fold |
| `mail.set_answer_window` | host or person | `replies` handler/fold |
| `mail.reply_sent` | `mail.actor`, host | `replies` handler/fold, `mail.actor` fold |
| `mail.reply_failed` | `mail.actor`, host | `replies` fold, `mail.actor` fold |
| `mail.reply_unknown` | `mail.actor`, host | `replies` fold, `mail.actor` fold |
| `sources.clock.tick` | clock driver | `outcall.queue`, `telegram_in`, `reviews_in`, `telegram_send`, `reviews_send`, `hooks_send` |
| `sources.outcall.answered` | HTTPS driver | `telegram_in`, `reviews_in` handlers |
| `sources.io.blob_stored` | blob or HTTPS driver | `outcall.queue` fold (`outcall.blobs`) |
| `sources.chat_added` | `sources_setup`, host | `telegram_in` fold |
| `sources.chat_removed` | `sources_setup`, host | `telegram_in` fold |
| `sources.settings_set` | `sources_setup`, host | `telegram_in` fold |
| `sources.reviews_settings` | `sources_setup`, host | `reviews_in` fold |
| `hooks.received` | webhook driver (not linked) or host | `hooks_in` handler |
| `sources.hook_settings` | `sources_setup`, host | `hooks_in` fold |
| `sources.submit_settings` | `sources_setup`, host | `submit_ask` fold, `sources_setup` fold |
| `mail.receive_window` | `mail.bridge` from `sources.message_window` | `mail.messages` fold, `replies` fold |
| `mail.access_set` | `inbox_setup` (grant or revoke), host | `inbox_view` fold |
| `mail.thread_erased` | `inbox_setup` (erase), host | `mail.messages`, `replies`, `inbox_view`, `mail.actor` |
| `mail.recipient_blob` | `mail.bridge` from `sources.recipient_blob` | `mail.actor` fold |
| `mail.send_ended` | `mail.bridge` from `sources.send_ended` | `mail.actor` handler/fold |
| `sources.send_wanted` | `mail.bridge` from `mail.send_wanted` | `telegram_send` (channel 1), `reviews_send` (2), `hooks_send` (4, 6) |
| `sources.send_cancel` | `mail.bridge` from `mail.send_cancel` | `telegram_send`, `reviews_send`, `hooks_send` |
| `sources.outcall.answered_blobs` | HTTPS driver | `telegram_send`, `reviews_send`, `hooks_send` |
| `sources.reviews_target` | host or configuration (no module emits it) | `reviews_in` fold |
| `mail.recipient_blob_long` | `mail.bridge` from `sources.recipient_blob_long` | `mail.actor` fold |
| `sources.send_wanted_long` | `mail.bridge` from `mail.send_wanted_long` | `reviews_send` (channel 2), `hooks_send` (channels 4, 6) |
| `sources.send_wanted_page` | `mail.bridge` from `mail.send_wanted_page` | `hooks_send` (channels 3, 5) |
| `mail.io.blob_stored` | blob driver | `mail.bridge` (no-op handler) |

## What is external

- All 61 `inbox.mail` entries, all 50 `inbox.sources` entries, and all 7 `inbox.foreign` entries are `EV_EXTERNAL`.
- Catalog entry counts are `inbox.mail` 61, `inbox.sources` 50, and `inbox.foreign` 7; tool row counts are 19 in
  `mail_inbox_rows` and 6 in `sources_submit_rows` (25 rows in the club tables).
- `mail.waiting_summary` is an external outlet that an application may route to another system. Its counts reveal
  only that messages exist, which is why the receiving side must show them to owners only.
- No secret, raw chat id, raw account id, reviewer display name, or message/comment text enters any event.

## Answer window propagation from `hooks_in` to `mail.replies`

`hooks_in` emits `sources.message_window` (48 B) immediately after `sources.message_ready` with the record's
`window_closes_utc`. `mail.bridge` folds it into its 32-entry pending ring and emits `mail.receive_window` when the
matching `mail.message_received` arrives. `mail.messages` folds it into the message slot (exposed via
`mail_messages_window_closes_utc`), and `mail.replies` folds it into the thread slot (the latest inbound message's
close time rules). Approval is refused when either limit is passed: reason `17` for the per-record close time, or
reason `12` for the per-channel `mail.set_answer_window` setting (default 0 means no channel limit).

## Retention promise and remaining gap

`mail.messages` removes each message's `text_hash`, `sender_hash`, and `text_bytes` reference once its retention
deadline passes (default 30 days open, 7 days closed, configurable 1..365 days per channel). It emits
`mail.message_removed` once per message, keeps the small metadata record in terminal state `removed` (5), and records
the removed hash in a 1,024-entry ring (oldest overwritten beyond capacity, then answering `0`).
`inbox_blob_fate(context, hash)` returns `0` unknown, `1` present while any non-removed message or unswept reply
holds `hash`, or `2` removed once the last reference has been swept.

**Remaining gap:** each message text does not yet have its own removable blob. A driver change is still needed to
slice each decoded text range from `sources.text_span` and store it under `text_hash` in a removable blob store.
`lib/drv/blobs` removes no blob, and no driver consumes `inbox_blob_fate` yet. Until that driver exists, the entire
HTTP answer blob is the unit of removal. A message text inside a shared answer blob can therefore remain on disk
until the last message in that same answer blob expires (up to 30 days after arrival for an open message in the same
poll answer, even if another message in that answer was marked answered or dropped and reached its 7-day deadline
earlier).

## Linking requirements

`apps/club/app/club_app.c` links `inbox_system` as system index 7 (`CLUB_INBOX`); its `club_tables` includes both
`mail_inbox_table` and `sources_submit_table`.

Routes in `apps/club/app/club_inbox_routes.h` (11):

- Front to inbox: `mcp.call_request_8` to `inbox.foreign` 0 and `mcp.endpoints_verdict` to `inbox.foreign` 1.
- Inbox to Front: `mail.call_reply`, `mail.declare_row`, `sources.call_reply`, `sources.declare_row` to `mcp` kinds.
- Venue to inbox, with `.backfill = true`: `people.added`, `people.named`, `people.email_set`, `people.removed`,
  `people.owners_seeded` into `inbox.foreign` entries 2..6.

Bindings in `apps/club/app/club_inbox_bindings.h` (27):

- Clock (5 rows): `mail.clock.tick`, `sources.clock.tick`, `mail.clock.wake`, `sources.clock.wake`, and
  `rt.step_refused` to `ROOT_DRIVER_CLOCK`.
- HTTPS outcall (4 rows): `sources.outcall.request` with `sources.outcall.answered`, and
  `sources.outcall.request_blobs` with `sources.outcall.answered_blobs`, on `ROOT_DRIVER_HTTPS` backed by
  `lib/drv/blobs`. The `outcall.queue` instance has `outcall.blobs.system = 8`, 16 queue slots, and services 1..6:
  1 Telegram poll, 2 reviews poll, 3 Telegram send, 4 reviews send, 5 Page send, 6 Instagram send.
- Blob driver (2 rows): `mail.io.blob_part` and `mail.io.blob_close` with reply `mail.io.blob_stored` to
  `ROOT_DRIVER_BLOBS`.
- Drop (18 rows): `sources.message_ready`, `sources.message_window`, `sources.recipient_blob`,
  `sources.recipient_blob_long`, `sources.send_ended`, `sources.poll_started`, `sources.poll_ended`,
  `sources.text_span`, `sources.review_seen`, `sources.submit_answered`, `mail.reply_ready`, `mail.send_wanted`,
  `mail.send_wanted_long`, `mail.send_wanted_page`, `mail.send_cancel`, `mail.send_refused`,
  `mail.reply_unsupported`, and `mail.waiting_summary` to `ROOT_DRIVER_DROP`.

Credential names by module template:

- Telegram (`telegram_in`, `telegram_send`): `TELEGRAM_BOT_TOKEN` as `CRED_SECRET` in
  `/bot<TELEGRAM_BOT_TOKEN>/getUpdates` and `/sendMessage`, bound to host `api.telegram.org`.
- Reviews (`reviews_in`, `reviews_send`): `GMB_ACCOUNT_ID` and `GMB_LOCATION_ID` as `CRED_IDENTITY` in review paths;
  `GMB_CLIENT_ID`, `GMB_CLIENT_SECRET`, and `GMB_REFRESH_TOKEN` as `CRED_PERCENT(CRED_SECRET(...))` in the
  `oauth2.googleapis.com/token` form body; `GMB_TAKEN_HOSTS` passage from `oauth2.googleapis.com` to
  `mybusiness.googleapis.com`; the captured `access_token` is the bearer for both list and reply calls.
- Page (`hooks_send`): `FACEBOOK_PAGE_TOKEN` as bearer, bound to host `graph.facebook.com`.
- Instagram (`hooks_send`): `IG_ACCESS_TOKEN` as bearer, bound to host `graph.facebook.com`.

An application must also:

- Provide the `sources.reviews_target` input (account and location) for reviews name checks; no module emits it and
  club binds no producer.
- Store each decoded recipient blob in `lib/drv/blobs` under the hash emitted in `sources.recipient_blob` or
  `sources.recipient_blob_long`: canonical decimal Telegram `chat_id`, review id, Page/Instagram comment id, or
  Page/Instagram message sender id. No production ingest edge in the tree does this; tests seed the blobs directly.
- Keep the blob system numbering aligned with `inbox` system number 8 for `outcall.blobs` and `io.blob_stored`.
- If binding the public webhook listener (`ROOT_DRIVER_HOOKS`), supply `PAGE_SECRET`, `PAGE_TOKEN`,
  `INSTAGRAM_SECRET`, and `INSTAGRAM_TOKEN`; `inbox` does not bind that driver today.

## Not yet built

- The public webhook endpoint is not linked into `inbox` or the club. `lib/drv/hooks` (request decision),
  `lib/drv/hookserve` (listener driver), and `lib/mod/hooks/catalog` (`hooks.received`, layout equal to
  `sources.hook_received`) exist. `inbox.sources` imports that library and `hooks_in` reads `hooks.received`, but club
  has no `ROOT_DRIVER_HOOKS` row or route for `hooks.received`, and no listener starts without `--hooks-port` and a
  binding.
- The per-text removable blob slicer driver, its removable store, and a sweep driver consuming `inbox_blob_fate`.
- A dedicated ingest-only MCP caller class in `lib/mod/call` or `lib/mod/mcpserve`; `submit_ask` uses
  `CALL_CALLER_READER` (2) with an allow-listed worker hash.
- Model readers, summaries, labels, and model-drafted text generation; `inbox_reply_draft_model` only records a
  caller-supplied text blob with `author_kind = 2` and the disclosure flag.
- Reply senders for channels other than 1..6 (notification mail channel 7 and channels 8..16 get
  `mail.reply_unsupported`), a signed Telegram webhook, and a Page/Instagram poll.
- An ingest edge in the club application that stores the decoded recipient blobs, and `apps/club/reads` coverage for
  the inbox tools.
