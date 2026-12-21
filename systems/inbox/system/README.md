# inbox.system

The system declaration of `inbox`, system 8 of Simple. It is not a module.
It declares the `mail` and `sources` subsystems with `inbox.foreign` and no shared instances.
No application links `inbox_system` yet.

| Part | Content |
|---|---|
| subsystem `mail` (slot 1) | `mail.messages`, `mail.replies`, `mail.inbox_view`, `mail.inbox_ask`, `mail.inbox_setup`, `declare.rows`, `call.unwrap_8`, `mail.actor`, `mail.mail_link`, `mail.bridge`, `mail.waiting_summary` (11 instances; catalog `inbox.mail`, 61 entries, libraries `clock`, `call`, `declare`, `io`) |
| subsystem `sources` (slot 2) | `sources.telegram_in`, `sources.reviews_in`, `sources.hooks_in`, `outcall.queue`, `sources.submit_ask`, `sources.sources_setup`, `declare.rows`, `call.unwrap_8`, `sources.telegram_send`, `sources.reviews_send`, `sources.hooks_send` (11 instances; catalog `inbox.sources`, 49 entries, libraries `clock`, `io`, `outcall`, `call`, `declare`) |
| foreign catalog | `inbox.foreign` (`call.request_8`, `endpoints.verdict`, 5 Venue `people.*` facts, scope 15) |
| shared | none (`NULL`) |
| inputs (39) | `mail`: `receive_message`, `receive_window`, `mark_seen`, `mark_answered`, `mark_dropped`, `set_retention`, `clock.tick`, `reply_draft`, `reply_edit`, `reply_rewrite`, `reply_approve`, `reply_withdraw`, `reply_resolve_unknown`, `set_answer_window`, `reply_sent`, `reply_failed`, `reply_unknown`, `access_set`, `thread_erased`, `recipient_blob`, `recipient_blob_long`, `send_ended`, `io.blob_stored`; `sources`: `clock.tick`, `outcall.answered`, `io.blob_stored`, `chat_added`, `chat_removed`, `settings_set`, `reviews_settings`, `reviews_target`, `hook_received`, `hook_settings`, `submit_settings`, `send_wanted`, `send_wanted_long`, `send_wanted_page`, `send_cancel`, `outcall.answered_blobs` |
| outlets (24) | `mail`: `reply_ready`, `io.blob_part`, `io.blob_close`, `clock.wake`, `send_wanted`, `send_wanted_long`, `send_wanted_page`, `send_cancel`, `send_refused`, `reply_unsupported`, `waiting_summary`; `sources`: `outcall.request`, `clock.wake`, `message_ready`, `message_window`, `poll_started`, `poll_ended`, `text_span`, `review_seen`, `submit_answered`, `recipient_blob`, `recipient_blob_long`, `send_ended`, `outcall.request_blobs` |
| initial | `outcall.queue`: `blobs.system` = 8; `mail` `declare.rows`: `mail_inbox_rows` (19 tools), `own` = `{8, 1}`; `sources` `declare.rows`: `sources_submit_rows` (6 tools), `own` = `{8, 2}` |
| budgets | `step_bytes` 4,194,304, `inbox_bytes` 196,608, `inbox_inputs` 8, `scratch_bytes` 266,240 |

## Wiring notes

- `evwire` allows cross-subsystem slot binds only for fold-only slots or handlers that emit only `clock.wake`,
  and `evreach` forbids self-routes (`from == into`).
- `sources.message_ready` and `sources.message_window` are outlets of `sources`; `mail.receive_message` and
  `mail.receive_window` are inputs of `mail`.
- Both pairs carry identical byte-for-byte layouts (136 B and 48 B), pinned by `inbox_system` layout tests.
- The host loop forwards nine cross-subsystem pairs in FIFO order: `sources.message_ready` -> `mail.receive_message`,
  `sources.message_window` -> `mail.receive_window`, `sources.recipient_blob` -> `mail.recipient_blob`,
  `sources.recipient_blob_long` -> `mail.recipient_blob_long`, `mail.send_wanted` -> `sources.send_wanted`,
  `mail.send_wanted_long` -> `sources.send_wanted_long`, `mail.send_wanted_page` -> `sources.send_wanted_page`,
  `mail.send_cancel` -> `sources.send_cancel`, and `sources.send_ended` -> `mail.send_ended`.
- Application bindings for outbound sending: bind `sources.outcall.request` / `sources.outcall.answered` and
  `sources.outcall.request_blobs` / `sources.outcall.answered_blobs` on one `https_kinds` row backed by `blobs`,
  bind secret `TELEGRAM_BOT_TOKEN` to host `api.telegram.org`, bind secret `FACEBOOK_PAGE_TOKEN` to host
  `graph.facebook.com`, bind the review credentials (`GMB_ACCOUNT_ID`, `GMB_LOCATION_ID`, `GMB_CLIENT_ID`,
  `GMB_CLIENT_SECRET`, `GMB_REFRESH_TOKEN`) to `mybusiness.googleapis.com` and `oauth2.googleapis.com` with a
  `GMB_TAKEN_HOSTS` passage from `oauth2.googleapis.com` to `mybusiness.googleapis.com`, and have the ingest edge
  store each canonical decimal `chat_id` blob, each decoded review id blob, and each decoded Page comment or
  Page message sender id blob in
  `lib/drv/blobs` under the hash emitted in `sources.recipient_blob` or `sources.recipient_blob_long` before sending
  replies.
- `mail.replies` retains the `approved_utc + 90 days` anchor for sent replies (the earlier safe bound kept by
  `replies_check.c` and pinned by `replies_retention_test.c`).
- `outcall.queue` sits in `sources` alongside `telegram_in`, `reviews_in`, and `hooks_in`.
- `declare.rows` declares `inbox_submit` and `inbox_known` via `sources.declare_row` and receives `endpoints.verdict`.
- `call.unwrap_8` receives `call.request_8` via `inbox.foreign` and emits `sources.call_asked` to `submit_ask`.
- `sources.call_reply` and `sources.declare_row` route out to Front `mcp`.
- `hooks_in` does not use `outcall` or `clock.tick`; it reads stored webhook body blobs via `ev_view_blob`.
- `sources.hook_seen` and `sources.hook_ended` are folded inside `hooks_in` (not listed as outlets, matching sibling facts).
- `sources.hook_seen` carries per-record `window_closes_utc`, emitted as `sources.message_window` right after
  `sources.message_ready` and forwarded to `mail.receive_window`. `mail.replies` enforces both the thread's latest
  per-record close time (reason 17) and the per-channel `mail.set_answer_window` setting (reason 12).
- `telegram_in`, `reviews_in`, `telegram_send`, `reviews_send`, and `hooks_send` isolate their state in the shared
  `sources` subsystem by filtering `outcall.want`, `outcall.go`, and `outcall.done` by `service`, and matching
  `outcall.answered` and `outcall.result` by `go_seq`.
- `mail_actor` routes channel `1` threads to `telegram_send`, channel `2` threads to `reviews_send`, channel `3`
  threads to `hooks_send` Page messages, and channel `4` threads to `hooks_send` Page comments; other channels
  answer `mail.reply_unsupported`. Page message sends recheck the answer window at send time and fail with the
  `window closed` class when it closed between approval and send.
- `reviews_in` emits `sources.recipient_blob_long` for each accepted review with a lawful review id under the
  configured account and location (`sources.reviews_target`), `blob_hash = SHA-256(review id)`, `blob_bytes`
  `1..128`, and `channel = 2`; the application ingest edge must store the decoded review id bytes under that hash.
  Reviews whose name does not match the target account and location, or whose id is not a lawful path segment, get
  no recipient blob; the thread is readable and a reply to it ends `failed` before any call.
- `reviews_send` targets `PUT /v4/accounts/<account>/locations/<location>/reviews/<review id>/reply` with body
  `{"comment":"<reply text>"}`, reference method `accounts.locations.reviews.updateReply`. Its fixed path uses the
  same `GMB_ACCOUNT_ID`/`GMB_LOCATION_ID` identities as `reviews_in`; the review id is a path-segment blob and the
  text is a JSON-string blob. Reply text over `4096` bytes fails with the too-long class before any call.
- `hooks_in` emits `sources.recipient_blob_long` for each accepted Page comment with a lawful comment id (`blob_hash =
  SHA-256(comment id)`, `blob_bytes` `1..128`, `channel = 4`) and each accepted Page direct message with a lawful
  sender id (`blob_hash = SHA-256(sender id)`, `blob_bytes` `1..128`, `channel = 3`); unlawful ids get none and
  the thread stays readable.
- `hooks_send` handles service `5` operation `6` (`POST /v21.0/<comment id>/comments`, form body
  `message=<reply text>`, `FACEBOOK_PAGE_TOKEN` bearer) and operation `7` (assumed Graph Send API form
  `POST /v21.0/me/messages`, form body `recipient={"id":"<sender id>"}&messaging_type=RESPONSE&message=<text>`).
  Both forms are assumed because the repository states neither call. Reply text over `8192` bytes fails with the
  too-long class before any call. The Page message call goes privately to the person and is refused after its
  answer window closes.
- `inbox_blob_fate(context, hash)` combines `mail_messages_blob_fate` and `mail_replies_blob_fate` (`1` present if
  either holds the hash live, else `2` removed if either removed it, else `0` unknown).
- `mail.waiting_summary` reads `mail.messages` and `mail.replies` and emits `mail.waiting_summary` from `clock.tick`
  when its waiting count, oldest arrival, or pending approved/unknown reply count changes, and once after a start.

## Budgets and plan sizes

- With the `front` and `venue` stand-ins and 11 routes in `inbox_bench`, `evplan_need` returns `kinds` 195, `refs` 258, `instances` 24.
- `evplan_largest_input` is 65,512 bytes (`outcall.answered`).
- `step_bytes` is 4,194,304 (the next power of two above the worst-case `sources` tick bound plus 80 bytes).
- The large tick bound comes from `outcall.queue`'s fan-out of up to 8 `outcall.go` records multiplied by the two
  codec handlers that each declare `outcall.request`.

## Tests

- `tests/inbox_system_test.c` — declaration, `inbox.foreign`, `declare.rows`, `call.unwrap_8`, budgets,
  `sources.message_ready` / `mail.receive_message` layout equality, strict and bench plan builds, and `inbox_blob_fate`.
- `tests/inbox_bounds_test.c` — `evplan_need` counts (195 kinds, 258 refs, 24 instances), step bounds against
  `step_bytes`, and `inbox_bytes` against `evplan_largest_input`.
- `tests/inbox_flow_test.c` — Telegram poll, review edit threading, person state marks, retention sweep with `simclock`,
  webhook DM/comment delivery and dedup, wrong-account and malformed drops, webhook reply window check, and full raw-log scan.
- `tests/inbox_fault_test.c` — restart mid-poll on both sources, credential refusal isolating each source, both sources
  due on the same tick with one call per service in flight, and webhook restart preserving records, dedup, and counters.
- `tests/inbox_submit_test.c` — tool declaration rows and `endpoints.verdict`, `call.request_8` unwrap with `starts` check,
  digest-only submit reaching `mail.messages` with channel 7, repeat returning `known`, unlisted caller refusal,
  raw id refusal with no echo in emitted entries, `inbox_known` bit mask, and restart preserving dedup memory.
- `tests/inbox_window_test.c` — webhook DM reply approved before close and refused after close with channel setting 0,
  later inbound moving the limit, restart keeping the limit, Telegram unaffected, and old log fold compatibility.
- `tests/inbox_access_test.c` — webhook DM listed in `waiting`, read by blob ref in `get`, responder draft and refused
  approval, owner approval, staff not-found for all 11 tools, removed person refusal, retention sweep (expired thread
  hidden, mixed thread reports `fate=removed | blob=none`), section 6 role-by-thread matrix with zero oracle and zero
  leaks, message text treated as data across 6 calls, and long-list blob ref with verified SHA-256.
- `tests/inbox_setup_test.c` — responder grant/revoke/expiry through owner tools, window change moving deadlines,
  switching sources off stopping ingest and polls, `erase_thread` sweeping blobs and hiding threads byte-identically
  with zero leaked text, and non-owner refusal on every setup action.
- `tests/inbox_replies_retention_test.c` — reply draft 7-day sweep, `get` fate, refused approval of a swept draft,
  shortened retention, immediate superseded draft sweep on approval, sticky disclosure across rewrites, raw-log scan,
  and old-log restart with bounded 32-per-tick sweep.
- `tests/inbox_hooks_actor_test.c` — full Page comment webhook through `hooks_in` to `hooks_send`: exact escaped form
  body, blob-derived comment path, secret-free auth header, hidden raw log text and comment id, refusal, unauthorized,
  timeout, restart, withdrawn, erased, outside-window, and messenger/review senders still routing.
- `tests/inbox_dm_actor_test.c` — full Page direct message webhook through `hooks_in` to `hooks_send`: exact
  escaped form request, private reply, hostile text and sender id hidden from the raw log, window last-second send and
  after-close failed window class, refusal, unauthorized, timeout, and restart in flight.
- `tests/inbox_actor_test.c` — full `evhost` + `simfs` + `blobs` + `secrets` + `https` actor tests with a scripted
  Telegram twin: JSON-escaped hostile text from blobs, secret hiding, full `telegram_in` to `telegram_send` chain,
  withdrawn/edited/erased/missing-blob refusals, 400 refusal, bounded 429 retry (3 attempts), timeout and restart
  ending `unknown` with no resend, unsupported channel staying `approved`, and model-draft disclosure flag.
- `tests/inbox_link_test.c` — owner explicit link/unlink through the tool, `get` shows `person_id`, `waiting` shows
  `linked` flag only, granted responder refused and audited, erase and `people.removed` clear links, inbound message
  identifiers stay unlinked, module-table isolation check, and confirmation check without existence oracle.
