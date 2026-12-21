# mail.messages

Pure state module for inbound messages and threads in `systems/inbox/mail`.
It holds no writable static data, performs no I/O, reads no clock, and calls no other module.
Only `lib/fmt/sha256` is used to derive deterministic identifiers.

Design source: [docs/posting/reading.md](../../../../docs/posting/reading.md).

## Identity and untrusted text rule

- `message_id` is the first 16 bytes of `SHA-256(channel_u8 || ext_id_hash[32] || thread_key_hash[32])`.
- `thread_id` is the first 16 bytes of `SHA-256(channel_u8 || thread_key_hash[32])`.
- The ingest edge hashes the far-side message id, thread key, sender reference, and message body before emitting `mail.receive_message`.
- No raw text byte, sender mark, or external id enters any event, state slot, or selector.
- No field selects a tool, recipient, or address.
- Receiving the same `(channel, ext_id_hash, thread_key_hash)` again while present in state (including `removed`) is an idempotent no-op.

## States and transitions

States match `reading.md`: `new` (1), `seen` (2), `answered` (3), `dropped` (4, `dismissed`), `removed` (5, `expired`).
- `new` -> `seen`, `answered`, `dropped`, `removed`.
- `seen` -> `answered`, `dropped`, `removed`.
- `answered` -> `removed`.
- `dropped` -> `removed`.
- `removed` is terminal.

Illegal transitions and unknown ids emit `mail.rejected` with `MAIL_REJECT_BAD_TRANSITION` (5) or `MAIL_REJECT_NOT_FOUND` (6).

## Retention sweep

- Time arrives only in `clock.tick` (`at_s`) and event headers (`time_us`).
- Per-channel defaults: `30` days open, `7` days closed. Both are bounded to `1..365` days.
- Deadline for `new`/`seen`: `received_utc + open_days * 86400` (saturating at `INT64_MAX`).
- Deadline for `answered`/`dropped`: the earlier of the open deadline and `closed_utc + closed_days * 86400`.
- A message is due at `now_s >= deadline_utc`. One second before the deadline it stays live.
- On each tick at most `32` `mail.message_removed` facts are emitted (oldest deadline first, tie-break `message_id`).
- The rest follow on subsequent ticks.
- Folding `mail.message_removed` keeps `(message_id, thread_id, channel, times, state, remove_reason)`, records the
  removed non-zero `text_hash` in a bounded ring (`MAIL_REMOVED_HASHES_CAP = 1024`), and zeroes `text_hash`,
  `sender_hash`, and `text_bytes`.
- `mail_messages_blob_fate` returns three values: `0` (`MAIL_FATE_UNKNOWN`, never seen or forgotten past the ring
  bound), `1` (`MAIL_FATE_PRESENT`, still held by at least one non-removed message), and `2` (`MAIL_FATE_REMOVED`,
  no live message holds the hash and it is in the removed ring).
- Beyond 1,024 distinct removed hashes, the oldest removed hash is overwritten and then answers `0` (`unknown`).
- Folding `mail.receive_message` caches the pending `(channel, ext_id_hash, message_id)` for the immediately
  following `mail.message_received`. Folding `mail.receive_window` records `window_closes_utc` on the matching
  message slot. Old logs without `mail.receive_window` leave `window_closes_utc = 0` (`none`).

## Capacities and eviction

- `MAIL_MESSAGES_CAP = 1024` messages, `MAIL_THREADS_CAP = 256` threads, `MAIL_SWEEP_MAX = 32` removals per tick,
  `MAIL_REMOVED_HASHES_CAP = 1024` removed hashes.
- `mail_messages_book` is 223,456 bytes (`mail_message_slot` 176 B, `mail_pending_ext` 72 B, `mail_thread_slot` 40 B,
  `mail_retention_slot` 8 B).
- When messages are full: evict the oldest `removed` record first, then the oldest `answered` or `dropped` record
  (by `received_utc`, tie-break `message_id`).
- When threads are full and a new `thread_id` arrives: evict the oldest empty thread first, then the oldest thread with zero
  `new`/`seen` messages (clearing its remaining non-waiting messages).
- A new message never evicts a `new` or `seen` message. When no evictable slot exists, `mail.receive_message` is refused with `MAIL_REJECT_FULL` (1).
- Known limit: once a message is evicted past capacity, duplicate suppression no longer remembers its id.

## Selectors and access control

- `mail_messages_find` — look up one message by `message_id`.
- `mail_messages_find_thread` — look up one thread by `thread_id`.
- `mail_messages_waiting` — count of `new`, `seen`, and total waiting messages for one channel.
- `mail_messages_thread` — list a thread's messages oldest first (`received_utc`, tie-break `message_id`).
- `mail_messages_removal_queue` — list non-removed messages due at `now_utc`, oldest deadline first.
- `mail_messages_blob_fate` — report `0` unknown, `1` present, or `2` removed for a blob hash.
- `mail_messages_window_closes_utc` — report a non-removed message's close time, or `false` (`none`) when absent.
- `mail_messages_thread_person` — report the explicitly linked `person_id` of a thread, or `0` when unlinked or absent.

Only `mail.thread_linked` sets `person_id` (and only when `0`). `mail.thread_unlinked`, `mail.thread_erased`, and
`people.removed` (`inbox.foreign` entry 5) clear it. Retention sweeps leave `person_id` intact.

A later access-control task must guard reads of selector `mail.messages` using `systems/house/shared/house_access` roles and no-existence-oracle rules.
