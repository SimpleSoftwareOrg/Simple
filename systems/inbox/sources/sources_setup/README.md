# sources.sources_setup

Pure owner-only setup module for `systems/inbox/sources`.
It holds no writable static data, performs no I/O, reads no blob bytes, and stores no raw chat id or account id.

Design source: [docs/posting/reading.md](../../../../docs/posting/reading.md).

## Actions (tool family `inbox`, declared at `{8, 2}`)

| Tool | Name | Role | Args |
|---:|---|---|---|
| 2 | `inbox_source_settings` | Active owner only | (none) |
| 3 | `inbox_source_set` | Active owner only | `source`, `enabled?`, bounded source fields |
| 4 | `inbox_caller_add` | Active owner only | `source`, `person?`/`site?`/`product?`/`account_hash?`/`chat_hash?` |
| 5 | `inbox_caller_remove` | Active owner only | `source`, `person?`/`site?`/`product?`/`account_hash?`/`chat_hash?` |

Tools `0..1` and `>= 6` are ignored here (`sources.submit_ask` handles them).
Every handled call emits one metadata-only `sources.setup_viewed` audit entry and one `sources.call_reply`.

## Limits and rules

- Owner gate: `sources.setup_roles` folds `inbox.foreign` entries `2..6` (`people.*`) using the same newest-`time_us`
  and tombstone rules as `mail.inbox_roles`. Only active owners (`CALL_CALLER_PERSON`) are allowed.
- `source` enum: `telegram` (channel `1`), `reviews` (`2`), `hooks` (`3`), `submit` (`7`).
- Switching a source on or off emits `sources.source_enabled_set` (appended entry `8229`).
  For `submit`, disabling also emits `sources.submit_settings` with `worker_count = 0` while keeping the last
  non-empty worker list in `sources.setup_config` so re-enabling restores it.
- Bounds: `telegram` `period_s` `10..86400`, `timeout_s` `0..60`, `limit` `1..64`; `reviews` `period_s` `60..86400`,
  `cold_start_days` `0..90`; `hooks` `dm_window_s`/`comment_window_s` `1..31536000`; `submit` `rate_per_hour` `1..256`,
  `max_text_bytes` `1..1048576`.
- Caller caps: `submit` `4` workers and `16` sites (`[a-z0-9_-]{1,32}`); `hooks` `8` `(product, account_hash)` pairs;
  `telegram` `64` `chat_hash` digests. `hooks` and `telegram` accept 64-char lowercase hex hashes only.
- Audit selector `sources.setup_audit` (229,416 bytes): separate 2,048-row allowed and refused rings with the
  64 single-row per-person-per-day cap.

## Tests

- `tests/sources_setup_access_test.c`: owner-only gate on tools `2..5`, 64-row refused audit folding, ignored tools.
- `tests/sources_setup_actions_test.c`: defaults JSON, bounds refusals, source enable/disable, submit worker/site
  add/remove with disable/restore, hooks and telegram hash caller add/remove, and struct sizes.
- `tests/sources_setup_fuzz.c`: arbitrary JSON arguments, callers, and tool numbers over seeded state.
