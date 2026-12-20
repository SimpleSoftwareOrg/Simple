# inbox.system

The system declaration of `inbox`, system 8 of Simple. It is not a module.
It declares the `mail` and `sources` subsystems with no foreign catalog and no shared instances.
No application links `inbox_system` yet.

| Part | Content |
|---|---|
| subsystem `mail` (slot 1) | `mail.messages`, `mail.replies` (2 instances; catalog `inbox.mail`, 33 entries, library `clock`) |
| subsystem `sources` (slot 2) | `sources.telegram_in`, `sources.reviews_in`, `sources.hooks_in`, `outcall.queue` (4 instances; catalog `inbox.sources`, 29 entries, libraries `clock`, `io`, `outcall`) |
| foreign catalog | none (`NULL`) |
| shared | none (`NULL`) |
| inputs (25) | `mail`: `receive_message`, `mark_seen`, `mark_answered`, `mark_dropped`, `set_retention`, `clock.tick`, `reply_draft`, `reply_edit`, `reply_rewrite`, `reply_approve`, `reply_withdraw`, `reply_resolve_unknown`, `set_answer_window`, `reply_sent`, `reply_failed`, `reply_unknown`; `sources`: `clock.tick`, `outcall.answered`, `io.blob_stored`, `chat_added`, `chat_removed`, `settings_set`, `reviews_settings`, `hook_received`, `hook_settings` |
| outlets (8) | `mail`: `reply_ready`; `sources`: `outcall.request`, `clock.wake`, `message_ready`, `poll_started`, `poll_ended`, `text_span`, `review_seen` |
| initial | `outcall.queue`: `blobs.system` = 8 |
| budgets | `step_bytes` 2,097,152, `inbox_bytes` 196,608, `inbox_inputs` 8, `scratch_bytes` 49,152 |

## Wiring notes

- `evwire` allows cross-subsystem slot binds only for fold-only slots or handlers that emit only `clock.wake`,
  and `evreach` forbids self-routes (`from == into`).
- `sources.message_ready` is therefore an outlet of `sources` and `mail.receive_message` is an input of `mail`.
- Both entries carry the exact same 136-byte fixed layout, pinned by `inbox_system/message_ready_and_mail_receive_layout_match`.
- The host loop forwards every emitted `sources.message_ready` payload to `mail.receive_message`.
- `outcall.queue` sits in `sources` alongside `telegram_in`, `reviews_in`, and `hooks_in`.
- `hooks_in` does not use `outcall` or `clock.tick`; it reads stored webhook body blobs via `ev_view_blob`.
- `sources.hook_seen` and `sources.hook_ended` are folded inside `hooks_in` (not listed as outlets, matching sibling facts).
- `sources.hook_seen` carries per-record `window_closes_utc`, whereas `mail.replies` enforces `mail.set_answer_window`
  against host `received_utc` because `sources.message_ready` / `mail.receive_message` carry no timestamp or close time.
- `telegram_in` and `reviews_in` isolate their state in the shared `sources` subsystem by filtering `outcall.want`,
  `outcall.go`, and `outcall.done` by `service`, and matching `outcall.answered` and `outcall.result` by `go_seq`.
- `inbox_blob_fate(context, hash)` delegates to `mail_messages_blob_fate` (1 if any non-removed message still holds `hash`, else 0).

## Budgets and plan sizes

- `evplan_need` returns `kinds` 64, `refs` 85, `instances` 6.
- `evplan_largest_input` is 65,512 bytes (`outcall.answered`).
- `step_bytes` is 2,097,152 (the next power of two above the worst-case `sources` tick bound plus 80 bytes).
- The large tick bound comes from `outcall.queue`'s fan-out of up to 8 `outcall.go` records multiplied by the two
  codec handlers that each declare `outcall.request`.

## Tests

- `tests/inbox_system_test.c` — declaration, budgets, `sources.message_ready` / `mail.receive_message` layout equality,
  strict and bench plan builds, and `inbox_blob_fate`.
- `tests/inbox_bounds_test.c` — `evplan_need` counts, step bounds against `step_bytes`, and `inbox_bytes` against `evplan_largest_input`.
- `tests/inbox_flow_test.c` — Telegram poll (2 allowed, 1 dropped, offset once), review edit threading, person state marks,
  retention sweep with `simclock`, webhook DM/comment delivery and dedup, wrong-account and malformed drops,
  webhook reply window check (per-channel setting wins), and full raw-log scan for absence of text, names, ids, and tokens.
- `tests/inbox_fault_test.c` — restart mid-poll on both sources, credential refusal isolating each source, both sources
  due on the same tick with one call per service in flight, and webhook restart preserving records, dedup, and counters.
