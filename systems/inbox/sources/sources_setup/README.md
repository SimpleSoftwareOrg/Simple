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

- Owner gate: `sources.setup_roles` folds `inbox.foreign` entries `2..6` (`people.*`) using the same source-number
  and tombstone rules as `mail.inbox_roles`: the fact with the highest source number; a tie goes to the later delivery;
  time decides nothing. Only active owners (`CALL_CALLER_PERSON`) are allowed.
- `source` enum: `telegram` (channel `1`), `reviews` (`2`), `hooks` (`3`), `submit` (`7`).
- Switching a source on or off emits `sources.source_enabled_set` (appended entry `8229`).
  For `submit`, disabling also emits `sources.submit_settings` with `worker_count = 0` while keeping the last
  non-empty worker list in `sources.setup_config` so re-enabling restores it.
- Bounds: `telegram` `period_s` `10..86400`, `timeout_s` `0..60`, `limit` `1..64`; `reviews` `period_s` `60..86400`,
  `cold_start_days` `0..90`, `account_id` and `location_id` 1 to 32 digits; `hooks` `dm_window_s`/`comment_window_s` `1..31536000`; `submit` `rate_per_hour` `1..256`,
  `max_text_bytes` `1..1048576`.
- `account_id` and `location_id` emit `sources.reviews_target`. The first time both are needed; later one alone changes
  only that one. `inbox_source_settings` answers `numbers_set` 1 or 0 and never the numbers.
- Caller caps: `submit` `4` workers and `16` sites (`[a-z0-9_-]{1,32}`); `hooks` `8` `(product, account_hash)` pairs;
  `telegram` `64` `chat_hash` digests. `hooks` and `telegram` accept non-zero 64-char lowercase hex hashes only.
- Caller add and remove are idempotent: adding an existing caller and removing an absent caller are accepted.
  `submit` and `hooks` emit their settings event with the current effective values; `telegram` emits the chat change.
- Audit selector `sources.setup_audit` (229,416 bytes): separate 2,048-row allowed and refused rings with the
  64 single-row per-person-per-day cap.

## Tests

- `tests/sources_setup_access_test.c`: owner-only gate on tools `2..5`, 64-row refused audit folding, ignored tools.
- `tests/sources_setup_actions_test.c`: defaults JSON, bounds refusals, source enable/disable, submit worker/site
  add/remove with disable/restore, hooks and telegram hash caller add/remove, and struct sizes.
- `tests/sources_setup_audit_envelope_test.c`: refused call envelope fields, silent address drops, malformed JSON,
  service and inactive callers, unavailable state error, and one reply plus one viewed event per handled call.
- `tests/sources_setup_audit_settings_test.c`: settings keys, source enum, wrong types, duplicate keys, both sides
  of every bound, accepted limits, and a refused enabled change leaving state unchanged.
- `tests/sources_setup_numbers_test.c`: the two numbers of the reviews, alone, together, wrong, and in the settings.
- `tests/sources_setup_audit_callers_args_test.c`: caller keys, source errors, submit person and site refusals,
  site length and byte classes.
- `tests/sources_setup_audit_callers_hooks_test.c`: hooks product and account hash refusals, hash lengths,
  classes and all-zero values, and product values 1 and 2.
- `tests/sources_setup_audit_callers_telegram_test.c`: telegram chat hash refusals, hash lengths, classes and
  all-zero values.
- `tests/sources_setup_audit_callers_limits_test.c`: submit worker, submit site, hooks pair and telegram hash caps
  at the limit and one over, plus accepted remove-absent caller calls.
- `tests/sources_setup_audit_events_test.c`: stored people, owners, audit and config refusals and stale events.
- `tests/sources_setup_fuzz.c`: calls, malformed envelopes, stored event folds and cap-preset calls over seeded state.
