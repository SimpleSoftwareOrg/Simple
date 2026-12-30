# inbox.system

The system declaration of `inbox`, system 8 of Simple. It is not a module.
It declares the `mail` and `sources` subsystems with `inbox.foreign` and no shared instances.
`apps/club/app` links `inbox_system` at index 7 (`CLUB_INBOX`).

- **Subsystem `mail` (slot 1):** `mail.messages`, `mail.replies`, `mail.inbox_view`, `mail.inbox_ask`,
  `mail.inbox_setup`, `declare.rows`, `call.unwrap_8`, `mail.actor`, `mail.mail_link`, `mail.bridge`,
  `mail.waiting_summary` (11 instances). Catalog `inbox.mail`: 62 entries, 19 tool rows, libraries `clock`, `call`,
  `declare`, `io`.
- **Subsystem `sources` (slot 2):** `sources.telegram_in`, `sources.reviews_in`, `sources.hooks_in`, `outcall.queue`,
  `sources.submit_ask`, `sources.sources_setup`, `declare.rows`, `call.unwrap_8`, `sources.telegram_send`,
  `sources.reviews_send`, `sources.hooks_send` (11 instances). Catalog `inbox.sources`: 50 entries, 6 tool rows,
  libraries `clock`, `io`, `outcall`, `call`, `declare`, `hooks`.
- **Foreign catalog:** `inbox.foreign` (`call.request_8`, `endpoints.verdict`, 5 Venue `people.*` facts, scope 15,
  7 entries).
- **Shared:** none (`NULL`).
- **Inputs (39, counted from `inbox_inputs`):**
  - `mail` (23): `receive_message`, `receive_window`, `mark_seen`, `mark_answered`, `mark_dropped`, `set_retention`,
    `clock.tick`, `reply_draft`, `reply_edit`, `reply_rewrite`, `reply_approve`, `reply_withdraw`,
    `reply_resolve_unknown`, `set_answer_window`, `reply_sent`, `reply_failed`, `reply_unknown`, `access_set`,
    `thread_erased`, `recipient_blob`, `recipient_blob_long`, `send_ended`, `io.blob_stored`.
  - `sources` (16): `clock.tick`, `outcall.answered`, `io.blob_stored`, `chat_added`, `chat_removed`,
    `settings_set`, `reviews_settings`, `reviews_target`, `hooks.received`, `hook_settings`, `submit_settings`,
    `send_wanted`, `send_wanted_long`, `send_wanted_page`, `send_cancel`, `outcall.answered_blobs`.
- **Outlets (25, counted from `inbox_outlets`):**
  - `mail` (12): `reply_ready`, `io.blob_part`, `io.blob_close`, `clock.wake`, `send_wanted`, `send_wanted_long`,
    `send_wanted_page`, `send_cancel`, `send_refused`, `reply_unsupported`, `waiting_summary`, `waiting_for_posting`.
  - `sources` (13): `outcall.request`, `clock.wake`, `message_ready`, `message_window`, `poll_started`,
    `poll_ended`, `text_span`, `review_seen`, `submit_answered`, `recipient_blob`, `recipient_blob_long`,
    `send_ended`, `outcall.request_blobs`.
- **Initial:** `outcall.queue` has `blobs.system` = 8; `mail` `declare.rows` has `mail_inbox_rows` (19 tools) with
  `own` = `{8, 1}`; `sources` `declare.rows` has `sources_submit_rows` (6 tools) with `own` = `{8, 2}`.
- **Budgets:** `step_bytes` 4,194,304, `inbox_bytes` 196,608, `inbox_inputs` 8, `scratch_bytes` 266,240.

## Wiring notes

- All 62 `inbox.mail`, 50 `inbox.sources`, and 7 `inbox.foreign` entries are `EV_EXTERNAL`, so `mail.bridge` may
  handle and fold kinds of both subsystems in the same system step. There is no `ev_route` inside the system and no
  host forwarding of the cross-subsystem pairs.
- `mail.bridge` maps `sources.message_ready` to `mail.receive_message` (136 B each, byte-identical layouts),
  `sources.recipient_blob` to `mail.recipient_blob`, `sources.recipient_blob_long` to `mail.recipient_blob_long`,
  `mail.send_wanted` to `sources.send_wanted`, `mail.send_wanted_long` to `sources.send_wanted_long`,
  `mail.send_wanted_page` to `sources.send_wanted_page`, `mail.send_cancel` to `sources.send_cancel`, and
  `sources.send_ended` to `mail.send_ended`.
- `mail.bridge` also folds `sources.message_window` into its 32-entry pending ring and emits `mail.receive_window`
  (48 B, matching `sources.message_window`) when the matching `mail.message_received` arrives. Its
  `mail.io.blob_stored` handler is a no-op.
- `apps/club/app/club_inbox_routes.h` has 12 routes: Front to inbox for `call.request_8` and `endpoints.verdict`;
  inbox to Front for `mail.call_reply`, `mail.declare_row`, `sources.call_reply`, and `sources.declare_row`; inbox to
  posting for `mail.waiting_for_posting`; Venue to inbox for `people.added`, `people.named`, `people.email_set`,
  `people.removed`, and `people.owners_seeded`, with `.backfill = true`, into `inbox.foreign` entries 2..6.
- `apps/club/app/club_inbox_bindings.h` has 27 bindings: 5 to `ROOT_DRIVER_CLOCK` (`mail.clock.tick`,
  `sources.clock.tick`, both clock wakes, `rt.step_refused`); 4 to `ROOT_DRIVER_HTTPS` for
  `sources.outcall.request`/`answered` and `sources.outcall.request_blobs`/`answered_blobs`; 2 to
  `ROOT_DRIVER_BLOBS` for `mail.io.blob_part` and `mail.io.blob_close` with reply `mail.io.blob_stored`; and 18 to
  `ROOT_DRIVER_DROP` for the other outlets.
- Credential names: `TELEGRAM_BOT_TOKEN` (`CRED_SECRET`, host `api.telegram.org`) for `telegram_in` and
  `telegram_send`; `GBP_CLIENT_ID`,
  `GBP_CLIENT_SECRET`, and `GBP_REFRESH_TOKEN` (`CRED_PERCENT(CRED_SECRET(...))`), with `GBP_TAKEN_HOSTS` from
  `oauth2.googleapis.com` to `mybusiness.googleapis.com` for `reviews_in` and `reviews_send`; `FACEBOOK_PAGE_TOKEN`
  and `IG_ACCESS_TOKEN` (bearer, host `graph.facebook.com`) for `hooks_send`.
- `sources_setup` emits `sources.reviews_target` when an owner sets the account and location numbers. `reviews_in`
  keeps them; without them neither `reviews_in` nor `reviews_send` makes a call.
- `mail.replies` retains the `approved_utc + 90 days` anchor for sent replies (the earlier safe bound kept by
  `replies_check.c` and pinned by `replies_retention_test.c`).
- `outcall.queue` sits in `sources` with `blobs.system = 8`, 16 slots, and services 1..6; `sources_setup` and
  `submit_ask` use `sources.call_asked` from `call.unwrap_8`, while mail's `inbox_ask`, `inbox_setup`, and
  `mail.mail_link` handle `mail.call_asked`.
- `declare.rows` declares `inbox_submit` and `inbox_known` at `{8, 2}` and the 19 `inbox_*` rows at `{8, 1}`;
  `endpoints.verdict` is folded by the same subsystem. `mail.call_reply`, `mail.declare_row`, `sources.call_reply`,
  and `sources.declare_row` route out to Front `mcp`.
- `hooks_in` does not use `outcall` or `clock.tick`; it reads stored webhook body blobs via `ev_view_blob`.
  `sources.hook_seen` and `sources.hook_ended` are folded inside `hooks_in` (not listed as outlets, matching sibling
  facts).
- `hooks_in` emits `sources.message_window` after `sources.message_ready`; `mail.bridge` forwards the matching window
  as `mail.receive_window`. `mail.replies` enforces both the thread's latest per-record close time (reason 17) and the
  per-channel `mail.set_answer_window` setting (reason 12).
- `telegram_in`, `reviews_in`, `telegram_send`, `reviews_send`, and `hooks_send` isolate their state in the shared
  `sources` subsystem by filtering `outcall.want`, `outcall.go`, and `outcall.done` by `service`, and matching
  `outcall.answered` and `outcall.result` by `go_seq`.
- `mail_actor` routes channel 1 to `telegram_send`, channel 2 to `reviews_send`, channels 3 and 4 to `hooks_send`
  (Page message and Page comment), and channels 5 and 6 to `hooks_send` (Instagram message and Instagram comment);
  other channels emit `mail.reply_unsupported`. Page and Instagram message sends recheck the answer window at send
  time and fail with the `window closed` class when it closed between approval and send.
- `reviews_in` emits `sources.recipient_blob_long` for each accepted review with a lawful review id under the
  configured account and location (`sources.reviews_target`), `blob_hash = SHA-256(review id)`, `blob_bytes`
  `1..128`, and `channel = 2`. Reviews whose name does not match the target or whose id is not a lawful path segment
  get no recipient blob; the thread is readable and a reply to it ends `failed` before any call.
- `reviews_send` targets `PUT /v4/accounts/<account>/locations/<location>/reviews/<review id>/reply` with body
  `{"comment":"<reply text>"}`, reference method `accounts.locations.reviews.updateReply`. Its fixed path holds
  the two numbers of `sources.reviews_target`; the review id is a path-segment blob and the text is a JSON-string blob. Reply
  text over `4096` bytes fails with the too-long class before any call.
- `hooks_in` emits `sources.recipient_blob_long` for each accepted Page or Instagram comment with a lawful comment id
  (`channel = 4` Page, `channel = 6` Instagram) and each accepted direct message with a lawful sender id
  (`channel = 3` Page, `channel = 5` Instagram); `blob_hash = SHA-256(id)`, `blob_bytes` `1..128`. Unlawful ids get
  none and the thread stays readable.
- `hooks_send` handles service 5 operations 6 and 7 for Page (`POST /v26.0/<comment id>/comments` and assumed
  `POST /v26.0/me/messages`, `FACEBOOK_PAGE_TOKEN` bearer) and service 6 operations 8 and 9 for Instagram
  (`POST /v26.0/<comment id>/replies` and assumed `POST /v26.0/me/messages`, `IG_ACCESS_TOKEN` bearer). Both message
  forms recheck `window_closes_utc` and fail with the window-closed class after it closes. Reply text over `8192`
  bytes fails with the too-long class before any call.
- `inbox_blob_fate(system, hash)` reads the states of the system that it is given and combines `mail_messages_blob_fate` and `mail_replies_blob_fate` (`1` present if
  either holds the hash live, else `2` removed if either removed it, else `0` unknown). No driver consumes it yet.
- `mail.waiting_summary` reads `mail.messages` and `mail.replies` and emits `mail.waiting_summary` and
  `mail.waiting_for_posting` from `clock.tick` when its waiting count, oldest arrival, or pending approved/unknown
  reply count changes, and once after a start. Only `mail.waiting_for_posting` is routed to posting.

## Budgets and plan sizes

- With the `front` and `venue` stand-ins and 11 routes in `inbox_bench`, `evplan_need` returns `kinds` 200, `refs` 258,
  `instances` 24.
- `evplan_largest_input` is 65,512 bytes (`outcall.answered`).
- `step_bytes` is 4,194,304 (the next power of two above the worst-case `sources` tick bound plus 80 bytes).
- The large tick bound comes from `outcall.queue`'s fan-out of up to 8 `outcall.go` records multiplied by the two
  codec handlers that each declare `outcall.request`.

## Tests

- `tests/inbox_system_test.c`: declaration, `inbox.foreign`, `declare.rows`, `call.unwrap_8`, budgets,
  `sources.message_ready`/`mail.receive_message` and window layout equality, strict and bench plan builds,
  `inbox_blob_fate`.
- `tests/inbox_bounds_test.c`: `evplan_need` counts (200 kinds, 258 refs, 24 instances), step bounds against
  `step_bytes`, and `inbox_bytes` against `evplan_largest_input`.
- `tests/inbox_line_test.c`: a full `outcall.queue` with all six services ready: five calls go in the first tick,
  the rest in order after a restart, none lost or sent twice.
- `tests/inbox_flow_test.c`: Telegram poll, review edit threading, person state marks, retention sweep with
  `simclock`, webhook DM/comment delivery and dedup, wrong-account and malformed drops, webhook reply window check,
  and full raw-log scan.
- `tests/inbox_fault_test.c`: restart mid-poll on both sources, credential refusal isolating each source, both sources
  due on the same tick with one call per service in flight, and webhook restart preserving records, dedup, counters.
- `tests/inbox_submit_test.c`: tool declaration rows and `endpoints.verdict`, `call.request_8` unwrap with `starts`,
  digest-only submit reaching `mail.messages` with channel 7, repeat returning `known`, unlisted caller refusal, raw
  id refusal with no echo in emitted entries, `inbox_known` bit mask, restart preserving dedup memory.
- `tests/inbox_window_test.c`: webhook DM reply approved before close and refused after close with channel setting 0,
  later inbound moving the limit, restart keeping the limit, Telegram unaffected, old-log fold compatibility.
- `tests/inbox_access_test.c`: webhook DM listed in `waiting`, read by blob ref in `get`, responder draft and refused
  approval, owner approval, staff not-found for all 11 tools, removed person refusal, retention sweep (expired thread
  hidden, mixed thread reports `fate=removed | blob=none`), section 6 role matrix with zero oracle and zero leaks,
  message text treated as data across 6 calls, long-list blob ref with verified SHA-256.
- `tests/inbox_setup_test.c`: responder grant/revoke/expiry through owner tools, window change moving deadlines,
  switching sources off stopping ingest and polls, `erase_thread` sweeping blobs and hiding threads byte-identically
  with zero leaked text, and non-owner refusal on every setup action.
- `tests/inbox_replies_retention_test.c`: reply draft 7-day sweep, `get` fate, refused approval of a swept draft,
  shortened retention, immediate superseded draft sweep on approval, sticky disclosure across rewrites, raw-log scan,
  and old-log restart with bounded 32-per-tick sweep.
- `tests/inbox_link_test.c`: owner explicit link/unlink through tools 17/18, `get` shows `person_id`, `waiting` shows
  `linked` flag only, granted responder refused and audited, erase and `people.removed` clear links, inbound identifiers
  stay unlinked, module-table isolation check, and confirmation check without existence oracle.
- `tests/inbox_actor_test.c`: full `evhost` + `simfs` + `blobs` + `secrets` + `https` actor tests with a scripted
  Telegram twin: JSON-escaped hostile text from blobs, secret hiding, full `telegram_in` to `telegram_send` chain,
  withdrawn/edited/erased/missing-blob refusals, 400 refusal, bounded 429 retry, timeout and restart ending `unknown`,
  unsupported channel staying `approved`, and model-draft disclosure flag.
- `tests/inbox_down_answer_actor_test.c`: a `5xx` whose body names a key, limit or refusal code, for the messenger and
  the review reply: sent once, `unknown`, locked for a second approval; a true refusal may go again.
- `tests/inbox_reviews_actor_test.c`: review polling to `reviews_send` reply, path/body/auth, secret and id hiding,
  refusal, unauthorized, timeout, restart, bad review ids, and text-length limit.
- `tests/inbox_hooks_actor_test.c`: full Page comment webhook through `hooks_in` to `hooks_send`: escaped form body,
  blob-derived comment path, secret-free auth header, hidden raw log text and comment id, refusal, unauthorized,
  timeout, restart, withdrawn, erased, outside-window, and messenger/review senders still routing.
- `tests/inbox_dm_actor_test.c`: full Page direct message webhook through `hooks_in` to `hooks_send`: escaped form
  request, private reply, hostile text and sender id hidden from the raw log, window last-second send and after-close
  failed window class, refusal, unauthorized, timeout, and restart in flight.
- `tests/inbox_instagram_actor_test.c`: Instagram comment and message webhook bodies through `hooks_in` to
  `hooks_send`: paths, escaped forms, `IG_ACCESS_TOKEN` auth, window last-second and after-close, refusal,
  unauthorized, timeout, and restart.
- `tests/inbox_hooks_down_actor_test.c`: a `5xx` whose body names a limit, key or refusal code, for a page comment and a
  direct message: sent once, `unknown`, locked for a second approval; a true limit or refusal may go again.

## Two forms: states apart from code and tables

The pattern is `systems/demo_tally/system/README.md`. `inbox_rows.h` holds the tables, `inbox_states.h` and `inbox_states.c` the states: one struct,
`inbox_memory`, the only writable data of the package. `inbox_system.c` is the form that is linked into a program; `inbox_file.c` has the same
rows with every `state` empty, for a host that gives the memory (`lib/rt/evgraft`). A new instance is a row in `inbox_rows.h` and a member
in `inbox_states.h`. There is no `simple_system` here: the file that a program opens is made by the application.

`tests/inbox_file_test.c`: both forms have the same rows but for the states, and `evgraft_graft` takes the file form and starts each state as told.
