# press_ask

In-memory store and posting-approval checks for presses that ask a question before writing `press.asked`.
Currently handles `posting.approve` only; `posting.schedule` and `notifications.mark_done` stay refused by `press`.

- `press_ask_reset()` clears the open questions, ports and scratch storage. Called by `clubd_press_told` on start and restart, so no question survives a restart.
- `press_ask_ports(mono, random)` stores the injected monotonic clock and random source (from `world->mono` and `world->random`). Tests may swap either port directly.
- `press_ask_tap(host, press, result)` reads the venue owners/people and posting states now, checks visibility (active owner and `POSTING_ROLE_READER`), verifies the post is waiting for a yes via `posting_ask_after_approve`, computes the sheet hash with `approval_words_sheet_hash`, checks `press->seen` against it, checks the post text fits whole (`8,192` bytes), draws 16 random bytes from `random`, writes the `ask` JSON with `lib/fmt/jw`, and opens the question in `screenasks`. Nothing is written to the event log.
- `press_ask_yes(press, result)` calls `screenasks_yes` with the request's person and `mono` time, returning the held action, arguments and `shown` hash only on `SCREENASKS_DONE`.
- `press_ask_no(press)` calls `screenasks_no` with the request's person and `mono` time.

Visibility refusals (unknown id, missing post, non-owner, missing reader role) all return the same sentence: `"This post is not here."`.
Title and lines are read from posting (`posting_sheets_title_of`, `posting_columns_channel_words`, `posts_text_of`), cleaned with `lib/fmt/jutf8`, and encoded with `lib/fmt/jw`. The post text keeps line breaks; hidden/bidi characters (except valid emoji joiners/selectors), other controls and invalid UTF-8 become spaces.
The stored `arguments` hold `{"post_id":"<32 hex>","content_hash":"<64 hex>"}` (128 bytes) built from the server's own computed hash, never from `press->seen`.

## Loop bounds

There are no nested loops in `press_ask`:

- `press_ask_is_owner`: scans at most `PEOPLE_OWNERS_MAX` entries.
- `press_ask_clean_text`: single forward pass over `source.len` (at most `90`, `32` or `8,192` bytes); `place` advances by at least 1 byte on every step and stops at `source.len` or `capacity`.
- `press_ask_same_bytes`: fixed loop of `EDITORIAL_HASH_BYTES` (32).
- `screenasks` operations: single passes bounded by `SCREENASKS_OPEN_MAX` (64) and `SCREENASKS_NUMBER_BYTES` (16).
- `posting_fields_parse_hex` and `posting_fields_format_hex`: bounded by 16 or 32 bytes.

Tests live in `apps/club/clubd/tests/page_press_ask_test.c`.
