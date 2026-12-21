# systems/inbox

`systems/inbox` holds inbound message and thread records as a separate system from `systems/posting`.
Inbound text is untrusted input and personal data. Message text, display names, and credentials never enter any event,
state slot, or selector. Every message refers to its text only by a 32-byte SHA-256 hash and a byte count.

Design source: [docs/posting/reading.md](../../docs/posting/reading.md).

## Numbering and subsystems

System number 8 (after `venue` 1, `money` 2, `outside` 3, `front` 4, `trade` 5, `house` 6, and `posting` 7).

| Subsystem | Scope | Package | Role |
|---|---:|---|---|
| `mail` | 1 | `mail/catalog` | 61-entry `inbox.mail` catalog (`clock`, `call`, `declare`, `io` libraries), lock file, 19 tool rows, tests |
| `mail` | 1 | `mail/messages` | Pure state module: messages, threads, retention sweep, eviction, selectors, fuzz target |
| `mail` | 1 | `mail/replies` | Pure state module: reply drafts, disclosure flag, answer windows, approval, outcomes, fuzz target |
| `mail` | 1 | `mail/mail_actor` | Pure outbound gatekeeper: re-checks approved replies, emits `send_wanted`/`send_cancel`/`reply_unsupported`, fuzz target |
| `mail` | 1 | `mail/inbox_view` | Pure state/view module: roles, grants, erased tombstones, split read audit, inline/blob answers, fuzz target |
| `mail` | 1 | `mail/inbox_ask` | Pure MCP tool handler (11 `inbox_*` tools), role/grant checks, zero oracle, read audit emitter, fuzz target |
| `mail` | 1 | `mail/inbox_setup` | Pure owner-only MCP tool handler (`inbox_settings`, grants, windows, retention, `erase_thread`), audit, fuzz |
| `mail` | 1 | `mail/mail_link` | Pure owner-only explicit thread-to-person link/unlink (`inbox_link_thread_person`, `inbox_unlink_thread_person`), audit, fuzz |
| `mail` | 1 | `mail/waiting_summary` | Pure state/emitter module: waiting message count, oldest arrival, pending reply count summary outlet, fuzz target |
| `mail` | 1 | `lib/mod/declare`, `lib/mod/call` | `declare.rows` emits 19 `inbox_*` rows at `{8, 1}`; `call.unwrap_8` unwraps `call.request_8` into `mail.call_asked` |
| `sources` | 2 | `sources/catalog` | 49-entry `inbox.sources` catalog (`clock`, `io`, `outcall`, `call`, `declare` libraries), lock file, 6 tool rows, tests |
| `sources` | 2 | `sources/telegram_in` | Pure Telegram Bot API polling module, request codec, streaming JSON parser, fuzz target |
| `sources` | 2 | `sources/telegram_send` | Pure Telegram Bot API reply sender using `outcall.request_blobs`, answer parser, fuzz target |
| `sources` | 2 | `sources/reviews_send` | Pure review reply sender using `outcall.request_blobs`, answer parser, fuzz target |
| `sources` | 2 | `sources/reviews_in` | Pure business profile reviews polling module with token refresh, parser, fuzz target |
| `sources` | 2 | `sources/hooks_in` | Pure inbound webhook parser for page and instagram bodies, blob-fed, recipient blobs for page comments and page messages, fuzz target |
| `sources` | 2 | `sources/hooks_send` | Pure Page comment and Page message reply sender using `outcall.request_blobs`, answer parser, fuzz target |
| `sources` | 2 | `sources/submit_ask` | Pure MCP tool handler (`inbox_submit`, `inbox_known`) accepting 64-hex digests only, dedup ring, rate limit, fuzz target |
| `sources` | 2 | `sources/sources_setup` | Pure owner-only MCP tool handler (`inbox_source_settings`, `inbox_source_set`, caller add/remove), audit, fuzz |
| `sources` | 2 | `lib/mod/outcall` | Instanced `outcall.queue` (`blobs.system` = 8), one call per service in flight |
| `sources` | 2 | `lib/mod/declare`, `lib/mod/call` | `declare.rows` emits tool declaration rows; `call.unwrap_8` unwraps `call.request_8` into `call.asked` |
| (foreign) | 15 | `foreign` | Foreign catalog `inbox.foreign` (`call.request_8`, `endpoints.verdict`, 5 Venue `people.*` facts), lock file, test |
| (root) | - | `system` | Composition root (`inbox_system`), `inbox_blob_fate`, and end-to-end system tests |

## Routes and host links

No `ev_route` crosses into or out of another system yet; no application links `systems/inbox`.
Inside `inbox`, `evwire` and `evreach` forbid self-routes and cross-subsystem handler binds that emit non-wake events,
so the host loop forwards nine pairs in FIFO order: `sources.message_ready` -> `mail.receive_message` (136 B),
`sources.message_window` -> `mail.receive_window` (48 B), `sources.recipient_blob` -> `mail.recipient_blob` (104 B),
`sources.recipient_blob_long` -> `mail.recipient_blob_long` (104 B), `mail.send_wanted` -> `sources.send_wanted` (160 B),
`mail.send_wanted_long` -> `sources.send_wanted_long` (160 B), `mail.send_wanted_page` ->
`sources.send_wanted_page` (168 B), `mail.send_cancel` -> `sources.send_cancel` (24 B), and
`sources.send_ended` -> `mail.send_ended` (64 B).

| From | Entry | To | Kind / Role |
|---|---|---|---|
| `sources` (`telegram_in`, `reviews_in`, `hooks_in`, `submit_ask`) | `sources.message_ready` (outlet) | `mail` (`messages`, `replies`) | `mail.receive_message` (input, forwarded by host) |
| `sources` (`hooks_in`) | `sources.message_window` (outlet) | `mail` (`messages`, `replies`) | `mail.receive_window` (input, forwarded by host) |
| `sources` (in/send codecs) | `outcall.want` | `sources` (`outcall.queue`) | Internal subsystem queue request |
| `sources` (`outcall.queue`) | `outcall.go` | `sources` (in/send codecs) | Internal subsystem dispatch with `go_seq` |
| `sources` (in/send codecs) | `outcall.request` / `outcall.request_blobs` (outlet) | HTTPS driver | External outgoing call (names secrets only) |
| HTTPS driver | `outcall.answered` / `outcall.answered_blobs` (input) | `sources` (in/send codecs) | External answer routed by `go_seq` |
| Blob driver | `io.blob_stored` (input) | `sources` (`outcall.queue`) | External blob notification (`outcall.blobs`) |
| `sources` (in/send codecs) | `outcall.result` | `sources` (`outcall.queue`) | Internal call outcome and `done_arg` |
| `sources` (`outcall.queue`) | `outcall.done` | `sources` (in/send codecs) | Internal completion and wake trigger |
| Clock driver | `clock.tick` (inputs) | `mail.messages`, `sources` (all 3) | External time ticks |
| `sources` (all 3) | `clock.wake` (outlet) | Clock driver | External next-wake hint |
| Person / host | `mail.reply_draft`, `mail.reply_edit`, `mail.reply_rewrite`, `mail.reply_approve`, `mail.reply_withdraw`, `mail.reply_resolve_unknown`, `mail.set_answer_window` (inputs) | `mail.replies` | External reply draft, approval, and answer window requests |
| `mail` (`replies`) | `mail.reply_ready` (outlet) | Future sender | Approved reply ready to send with fixed recipient mark and disclosure flag |
| Future sender | `mail.reply_sent`, `mail.reply_failed`, `mail.reply_unknown` (inputs) | `mail.replies` | External send outcome facts |
| `mail` (`replies`) | `mail.mark_answered` | `mail` (`messages`) | Internal subsystem request emitted when a reply is sent |
| Person / host | `mail.mark_seen`, `mail.mark_answered`, `mail.mark_dropped`, `mail.set_retention` (inputs) | `mail.messages` | External state transitions and retention config |
| Host config | `sources.chat_added`, `sources.chat_removed`, `sources.settings_set`, `sources.reviews_settings`, `sources.reviews_target`, `sources.hook_settings` (inputs) | `sources` (`telegram_in`, `reviews_in`, `hooks_in`) | External allow-list, own-account, and poll config |
| Webhook endpoint | `sources.hook_received` (input) | `sources` (`hooks_in`) | Verified body blob reference and arrival time (does not use `outcall` or `clock.tick`) |
| Tool worker | `call.request_8`, `endpoints.verdict` (foreign), `sources.submit_settings` (input) | `sources` (`call.unwrap_8`, `declare.rows`, `submit_ask`) | Unwraps tool calls, declares `inbox_submit` and `inbox_known`, submits digests (channel 7), emits `call.reply` and `declare.row` |
| `sources` | `sources.poll_started`, `sources.poll_ended`, `sources.text_span`, `sources.review_seen` (outlets) | Host / future slicer | External audit and span observations |
| `sources` (`hooks_in`, `submit_ask`) | `sources.hook_seen`, `sources.hook_ended`, `sources.submit_seen`, `sources.submit_refused`, `sources.submit_answered` | `sources` (`hooks_in`, `submit_ask`) | External entries folded inside their modules for dedup, rate limits, windows, and counters |
| `mail` (`waiting_summary`) | `mail.waiting_summary` (outlet) | Host / application route | External fixed 16 B waiting-message and pending-reply summary; see "What is external" |

## What is external

- All 61 `inbox.mail` entries and all 49 `inbox.sources` entries are marked `EV_EXTERNAL`.
- Declared inputs (39): the 23 `mail` inputs (including `mail.access_set`, `mail.thread_erased`, `mail.recipient_blob`,
  `mail.recipient_blob_long`, `mail.send_ended`, and `mail.io_blob_stored`), and the 16 `sources` inputs (`clock.tick`, `outcall.answered`,
  `io.blob_stored`, `chat_added`, `chat_removed`, `settings_set`, `reviews_settings`, `reviews_target`,
  `hook_received`, `hook_settings`, `submit_settings`, `send_wanted`, `send_wanted_long`, `send_wanted_page`, `send_cancel`,
  `outcall.answered_blobs`).
- Declared outlets (24): `mail.reply_ready`, `mail.io_blob_part`, `mail.io_blob_close`, `mail.clock_wake`,
  `mail.send_wanted`, `mail.send_wanted_long`, `mail.send_wanted_page`, `mail.send_cancel`, `mail.send_refused`, `mail.reply_unsupported`,
  `mail.waiting_summary`, `outcall.request`, `clock.wake`, `message_ready`, `message_window`, `poll_started`,
  `poll_ended`, `text_span`, `review_seen`, `sources.submit_answered`, `sources.recipient_blob`,
  `sources.recipient_blob_long`, `sources.send_ended`, and `outcall.request_blobs`.
- `mail.waiting_summary` is an external outlet that an application may route to another system. Its counts reveal
  only that messages exist, which is why the receiving side must show them to owners only.
- No secret, raw chat id, raw account id, reviewer display name, or message/comment text enters any event.

## Answer window propagation from `hooks_in` to `mail.replies`

`hooks_in` emits `sources.message_window` (48 B) immediately after `sources.message_ready` with the record's
`window_closes_utc`. The host forwards it as `mail.receive_window`. `mail.messages` folds it into the message slot
(exposed via `mail_messages_window_closes_utc`), and `mail.replies` folds it into the thread slot (the latest inbound
message's close time rules). Approval is refused when either limit is passed: reason `17` for the per-record close time,
or reason `12` for the per-channel `mail.set_answer_window` setting (default 0 means no channel limit).

## Retention promise and remaining gap

`mail.messages` removes each message's `text_hash`, `sender_hash`, and `text_bytes` reference once its retention
deadline passes (default 30 days open, 7 days closed, configurable 1..365 days per channel). It emits
`mail.message_removed` once per message, keeps the small metadata record in terminal state `removed` (5), and records
the removed hash in a 1,024-entry ring (oldest overwritten beyond capacity, then answering `0`).
`inbox_blob_fate(context, hash)` returns `0` unknown, `1` present while any non-removed message holds `hash`, or `2`
removed once the last reference has been swept.

**Remaining gap:** each message text does not yet have its own removable blob. A driver change is still needed to
slice each decoded text range from `sources.text_span` and store it under `text_hash` in a removable blob store.
Until that driver exists, the entire HTTP answer blob is the unit of removal. That means a message text inside a
shared answer blob can remain on disk until the **last** message in that same answer blob expires (up to 30 days
after arrival for an open message in the same poll answer, even if another message in that answer was marked
answered or dropped and reached its 7-day deadline earlier).

## Linking requirements

An application that links `systems/inbox` must provide:
- Routes from `venue` (`people.added`, `people.named`, `people.email_set`, `people.removed`, `people.owners_seeded`)
  into `inbox.foreign` entries 2..6.
- Routes from `front` (`mcp.call_request_8`, `mcp.endpoints_verdict`) into `inbox.foreign` entries 0..1, and routes
  back for `mail.call_reply`, `mail.declare_row`, `sources.call_reply`, and `sources.declare_row`.
- Host forwarding of all nine cross-subsystem pairs in FIFO order (messages, windows, recipient blob refs, long
  recipient refs, send requests, long send requests, Page message send requests, send cancels, and send outcomes).
- An HTTPS driver row binding both `outcall.request`/`outcall.answered` and
  `outcall.request_blobs`/`outcall.answered_blobs` with `lib/drv/blobs`, secret `TELEGRAM_BOT_TOKEN` bound to
  `api.telegram.org`, secret `FACEBOOK_PAGE_TOKEN` bound to `graph.facebook.com`, and the review credentials
  (`GMB_ACCOUNT_ID`, `GMB_LOCATION_ID`, `GMB_CLIENT_ID`, `GMB_CLIENT_SECRET`, `GMB_REFRESH_TOKEN`) bound to
  `mybusiness.googleapis.com`/`oauth2.googleapis.com` with a `GMB_TAKEN_HOSTS` passage from `oauth2.googleapis.com`
  to `mybusiness.googleapis.com`.
- An ingest edge that stores each canonical decimal `chat_id` blob, each decoded review id blob, each decoded Page
  comment id blob, and each decoded Page message sender id blob in `lib/drv/blobs` under the hash emitted in `sources.recipient_blob` or
  `sources.recipient_blob_long` (and note `blobs_put` emits `io.blob_stored.system = system + 1`, so `outcall.blobs`
  requires matching system numbering when the application wires `ev_application`).
- A blob upload path for callers to upload reply text blobs before calling `inbox_reply_draft` /
  `inbox_reply_draft_model` / `inbox_reply_rewrite`, and a driver for `mail.io_blob_part` / `mail.io_blob_close`
  long-list answers.
  (Owner grants, retention, answer windows, thread erasure, source switching, and caller lists are now handled
  in-system by `mail.inbox_setup` and `sources.sources_setup` through `call.request_8`.)

## Not yet built

Linking into the club application, a dedicated ingest caller class in `lib/mod/mcpserve`, sending replies on channels
other than Telegram, reviews, Page comments, and Page messages, Instagram sending, drafting text with a model,
other sources, and the per-text removable blob driver.
