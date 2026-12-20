# inbox.system

The system declaration of `inbox`, system 8 of Simple. It is not a module.
It declares the `mail` and `sources` subsystems with `inbox.foreign` and no shared instances.
No application links `inbox_system` yet.

| Part | Content |
|---|---|
| subsystem `mail` (slot 1) | `mail.messages`, `mail.replies`, `mail.inbox_view`, `mail.inbox_ask`, `mail.inbox_setup`, `declare.rows`, `call.unwrap_8` (7 instances; catalog `inbox.mail`, 45 entries, libraries `clock`, `call`, `declare`, `io`) |
| subsystem `sources` (slot 2) | `sources.telegram_in`, `sources.reviews_in`, `sources.hooks_in`, `outcall.queue`, `sources.submit_ask`, `sources.sources_setup`, `declare.rows`, `call.unwrap_8` (8 instances; catalog `inbox.sources`, 39 entries, libraries `clock`, `io`, `outcall`, `call`, `declare`) |
| foreign catalog | `inbox.foreign` (`call.request_8`, `endpoints.verdict`, 5 Venue `people.*` facts, scope 15) |
| shared | none (`NULL`) |
| inputs (29) | `mail`: `receive_message`, `receive_window`, `mark_seen`, `mark_answered`, `mark_dropped`, `set_retention`, `clock.tick`, `reply_draft`, `reply_edit`, `reply_rewrite`, `reply_approve`, `reply_withdraw`, `reply_resolve_unknown`, `set_answer_window`, `reply_sent`, `reply_failed`, `reply_unknown`, `access_set`, `thread_erased`; `sources`: `clock.tick`, `outcall.answered`, `io.blob_stored`, `chat_added`, `chat_removed`, `settings_set`, `reviews_settings`, `hook_received`, `hook_settings`, `submit_settings` |
| outlets (13) | `mail`: `reply_ready`, `io.blob_part`, `io.blob_close`, `clock.wake`; `sources`: `outcall.request`, `clock.wake`, `message_ready`, `message_window`, `poll_started`, `poll_ended`, `text_span`, `review_seen`, `submit_answered` |
| initial | `outcall.queue`: `blobs.system` = 8; `mail` `declare.rows`: `mail_inbox_rows` (17 tools), `own` = `{8, 1}`; `sources` `declare.rows`: `sources_submit_rows` (6 tools), `own` = `{8, 2}` |
| budgets | `step_bytes` 2,097,152, `inbox_bytes` 196,608, `inbox_inputs` 8, `scratch_bytes` 266,240 |

## Wiring notes

- `evwire` allows cross-subsystem slot binds only for fold-only slots or handlers that emit only `clock.wake`,
  and `evreach` forbids self-routes (`from == into`).
- `sources.message_ready` and `sources.message_window` are outlets of `sources`; `mail.receive_message` and
  `mail.receive_window` are inputs of `mail`.
- Both pairs carry identical byte-for-byte layouts (136 B and 48 B), pinned by `inbox_system` layout tests.
- The host loop forwards every emitted `sources.message_ready` and `sources.message_window` payload in FIFO order.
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

- With the `front` and `venue` stand-ins and 11 routes in `inbox_bench`, `evplan_need` returns `kinds` 169, `refs` 154, `instances` 17.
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
