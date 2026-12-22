# mail.inbox_setup

Pure owner-only setup and erasure module for `systems/inbox/mail`.
It holds no writable static data, performs no I/O, reads no blob bytes, and writes no message text or sender mark.

Design source: [docs/posting/reading.md](../../../../docs/posting/reading.md).

## Actions (tool family `inbox`, declared at `{8, 1}`)

| Tool | Name | Role | Args |
|---:|---|---|---|
| 11 | `inbox_settings` | Active owner only | `channel?` |
| 12 | `inbox_access_grant` | Active owner only | `person`, `thread_id?`, `end_utc?` |
| 13 | `inbox_access_revoke` | Active owner only | `person`, `thread_id?` |
| 14 | `inbox_window_set` | Active owner only | `channel`, `window_s` |
| 15 | `inbox_retention_set` | Active owner only | `channel`, `open_days`, `closed_days` |
| 16 | `inbox_erase_thread` | Active owner only | `thread_id`, `confirm` |

Tools `0..10` and `>= 17` are ignored here (`mail.inbox_ask` handles `0..10`; `mail.mail_link` handles `17..18`).
Every handled call (tool `11..16`, own address, valid ticket) emits one metadata-only `mail.setup_viewed` audit entry
and one `mail.call_reply` in the same step. Calls for another system or subsystem are dropped without a trace.

## Limits and rules

- Owner gate: `CALL_CALLER_PERSON`, active in `mail.inbox_roles`, matching an owner email (ASCII case-insensitive).
  Non-owners receive `Refused: owner access is required.\n` or `Refused: caller not permitted.\n`.
- `inbox_access_grant`: refuses unknown or removed persons. `end_utc = 0` means no expiry; positive `end_utc` must be
  at or after `now_utc` and at most `31536000` seconds ahead.
- `inbox_window_set`: `channel` `1..16`, `window_s` `0..31536000` (`0` disables the channel limit).
- `inbox_retention_set`: `channel` `1..16`, `open_days` `1..30`, `closed_days` `1..7` (the ceilings in `reading.md`).
- `inbox_erase_thread`: `confirm` must equal `erase thread <32-hex-thread_id>`. It emits `mail.thread_erased` once
  (so `mail.inbox_view` returns `Not found: no such thread.\n` to every role immediately) and emits up to `64`
  `mail.message_removed` facts per call (`reason = 2`), turning blob fate to `2` (`removed`) when no live message
  shares the hash. Threads with over `64` live messages return `remaining > 0` for follow-up calls.
  Missing, expired, and erased threads return `Not found: no such thread.\n` (audit `3 not found`) and emit nothing.
- `erase_sender` is not built: `reading.md` defines no cross-channel sender erasure tool, sources hash sender marks
  differently (`reviews_in` hashes the review name, `submit_ask` takes opaque caller digests), and `mail.messages`
  zeroes `sender_hash` on removal.
- Audit selector `mail.inbox_setup_audit` (229,416 bytes): separate 2,048-row allowed and refused rings with the
  64 single-row per-person-per-day cap and folded `rest = 1` overflow row.

## Tests

- `tests/inbox_setup_access_test.c`: owner-only gate on tools `11..16`, unknown/removed grant refusal, `end_utc`
  bounds, revoke, 64-row refused audit folding, and out-of-range tool ignore.
- `tests/inbox_setup_actions_test.c`: settings defaults without personal data, window and note retention bounds,
  `erase_thread` confirmation, immediate tombstone and blob fate, 66-message batching, and struct sizes.
- `tests/inbox_setup_audit_envelope_test.c`: ticket and address refusals, malformed JSON, unknown keys, owner gate.
- `tests/inbox_setup_audit_args_basic_test.c`: settings, window, retention arguments, bounds, and unchanged settings.
- `tests/inbox_setup_audit_args_access_test.c`: grant and revoke arguments, expiry bounds, and acceptance behavior.
- `tests/inbox_setup_audit_erase_test.c`: erase arguments, confirmation mismatches, reused and expired threads not found.
- `tests/inbox_setup_audit_audit_test.c`: 2,048-row rings, 64-row per-person per-day cap across callers, audit drops,
  and audit helpers.
- `tests/inbox_setup_fuzz.c`: arbitrary JSON, argument refusal cases, envelopes, stored audits, and erase calls.
