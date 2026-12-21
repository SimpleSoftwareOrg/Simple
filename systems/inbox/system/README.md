# inbox.system

The system declaration of `inbox`, system 8 of Simple. It is not a module.
It declares the `mail` and `sources` subsystems with `inbox.foreign` and no shared instances.
No application links `inbox_system` yet.

| Part | Content |
|---|---|
| subsystem `mail` (slot 1) | `mail.messages`, `mail.replies`, `mail.inbox_view`, `mail.inbox_ask`, `mail.inbox_setup`, `declare.rows`, `call.unwrap_8`, `mail.actor`, `mail.mail_link` (9 instances; catalog `inbox.mail`, 54 entries, libraries `clock`, `call`, `declare`, `io`) |
| subsystem `sources` (slot 2) | `sources.telegram_in`, `sources.reviews_in`, `sources.hooks_in`, `outcall.queue`, `sources.submit_ask`, `sources.sources_setup`, `declare.rows`, `call.unwrap_8`, `sources.telegram_send` (9 instances; catalog `inbox.sources`, 45 entries, libraries `clock`, `io`, `outcall`, `call`, `declare`) |
| foreign catalog | `inbox.foreign` (`call.request_8`, `endpoints.verdict`, 5 Venue `people.*` facts, scope 15) |
| shared | none (`NULL`) |
| inputs (34) | `mail`: `receive_message`, `receive_window`, `mark_seen`, `mark_answered`, `mark_dropped`, `set_retention`, `clock.tick`, `reply_draft`, `reply_edit`, `reply_rewrite`, `reply_approve`, `reply_withdraw`, `reply_resolve_unknown`, `set_answer_window`, `reply_sent`, `reply_failed`, `reply_unknown`, `access_set`, `thread_erased`, `recipient_blob`, `send_ended`; `sources`: `clock.tick`, `outcall.answered`, `io.blob_stored`, `chat_added`, `chat_removed`, `settings_set`, `reviews_settings`, `hook_received`, `hook_settings`, `submit_settings`, `send_wanted`, `send_cancel`, `outcall.answered_blobs` |
| outlets (20) | `mail`: `reply_ready`, `io.blob_part`, `io.blob_close`, `clock.wake`, `send_wanted`, `send_cancel`, `send_refused`, `reply_unsupported`; `sources`: `outcall.request`, `clock.wake`, `message_ready`, `message_window`, `poll_started`, `poll_ended`, `text_span`, `review_seen`, `submit_answered`, `recipient_blob`, `send_ended`, `outcall.request_blobs` |
| initial | `outcall.queue`: `blobs.system` = 8; `mail` `declare.rows`: `mail_inbox_rows` (19 tools), `own` = `{8, 1}`; `sources` `declare.rows`: `sources_submit_rows` (6 tools), `own` = `{8, 2}` |
| budgets | `step_bytes` 2,097,152, `inbox_bytes` 196,608, `inbox_inputs` 8, `scratch_bytes` 266,240 |

## Wiring notes

- `evwire` allows cross-subsystem slot binds only for fold-only slots or handlers that emit only `clock.wake`,
  and `evreach` forbids self-routes (`from == into`).
- `sources.message_ready` and `sources.message_window` are outlets of `sources`; `mail.receive_message` and
  `mail.receive_window` are inputs of `mail`.
- Both pairs carry identical byte-for-byte layouts (136 B and 48 B), pinned by `inbox_system` layout tests.
- The host loop forwards six cross-subsystem pairs in FIFO order: `sources.message_ready` -> `mail.receive_message`,
  `sources.message_window` -> `mail.receive_window`, `sources.recipient_blob` -> `mail.recipient_blob`,
  `mail.send_wanted` -> `sources.send_wanted`, `mail.send_cancel` -> `sources.send_cancel`, and
  `sources.send_ended` -> `mail.send_ended`.
- Application bindings for outbound sending: bind `sources.outcall.request` / `sources.outcall.answered` and
  `sources.outcall.request_blobs` / `sources.outcall.answered_blobs` on one `https_kinds` row backed by `blobs`,
  bind secret `TELEGRAM_BOT_TOKEN` to host `api.telegram.org`, and have the ingest edge store each canonical decimal
  `chat_id` blob in `lib/drv/blobs` before sending replies.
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
- `telegram_in` and `reviews_in` isolate their state in the shared `sources` subsystem by filtering `outcall.want`,
  `outcall.go`, and `outcall.done` by `service`, and matching `outcall.answered` and `outcall.result` by `go_seq`.
- `inbox_blob_fate(context, hash)` combines `mail_messages_blob_fate` and `mail_replies_blob_fate` (`1` present if
  either holds the hash live, else `2` removed if either removed it, else `0` unknown).

## Budgets and plan sizes

- With the `front` and `venue` stand-ins and 11 routes in `inbox_bench`, `evplan_need` returns `kinds` 184, `refs` 198, `instances` 20.
- `evplan_largest_input` is 65,512 bytes (`outcall.answered`).
- `step_bytes` is 2,097,152 (the next power of two above the worst-case `sources` tick bound plus 80 bytes).
- The large tick bound comes from `outcall.queue`'s fan-out of up to 8 `outcall.go` records multiplied by the two
  codec handlers that each declare `outcall.request`.

## Tests

- `tests/inbox_system_test.c` — declaration, `inbox.foreign`, `declare.rows`, `call.unwrap_8`, budgets,
  `sources.message_ready` / `mail.receive_message` layout equality, strict and bench plan builds, and `inbox_blob_fate`.
- `tests/inbox_bounds_test.c` — `evplan_need` counts, step bounds against `step_bytes`, and `inbox_bytes` against `evplan_largest_input`.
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
- `tests/inbox_actor_test.c` — full `evhost` + `simfs` + `blobs` + `secrets` + `https` actor tests with a scripted
  Telegram twin: JSON-escaped hostile text from blobs, secret hiding, full `telegram_in` to `telegram_send` chain,
  withdrawn/edited/erased/missing-blob refusals, 400 refusal, bounded 429 retry (3 attempts), timeout and restart
  ending `unknown` with no resend, unsupported channel staying `approved`, and model-draft disclosure flag.
- `tests/inbox_link_test.c` — owner explicit link/unlink through the tool, `get` shows `person_id`, `waiting` shows
  `linked` flag only, granted responder refused and audited, erase and `people.removed` clear links, inbound message
  identifiers stay unlinked, module-table isolation check, and confirmation check without existence oracle.
