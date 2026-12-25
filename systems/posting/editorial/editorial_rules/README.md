# editorial.rules

Pure module for `systems/posting` subsystem `editorial` that decides when an approved post may go out and
which text may not be published. All state lives in caller-owned `rules_state`; there is no allocation, no
writable static data, no I/O, and no clock read.

## Capacities and limits

| Resource | Limit | On overflow or violation |
|---|---:|---|
| Channels | 16 (ids 1..16) | `RULES_REFUSE_BAD_CHANNEL` |
| Quiet local dates | 64 | `RULES_REFUSE_FULL` |
| Restricted terms | 128 | `RULES_REFUSE_FULL` |
| Restricted term length | 64 UTF-8 bytes (1..64, no NUL) | `RULES_REFUSE_TERM_TOO_LONG` / `RULES_REFUSE_BAD_TERM` |
| Scheduled post slots | 256 | `RULES_REFUSE_FULL` |
| Supported years | 1970..2199 (days 0..84005) | `RULES_TIME_INVALID` / `RULES_REFUSE_BAD_DATE` |
| UTC offset range | -64800..64800 seconds | `RULES_REFUSE_BAD_RULE` |
| Backward day search bound | 366 days | stops search and reports first refusal reason |

## Local time and daylight saving

The venue time zone is configured by `rules_zone_set` using two offsets (`std_offset_s`, `dst_offset_s`) and two
switch rules of the form "last Sunday of month M at hour H UTC". Both northern and southern hemisphere month
orders are supported. A fixed-offset zone sets `std_offset_s == dst_offset_s` with both months zero.

- `rules_utc_to_local` computes civil date, clock time, weekday (0 Monday .. 6 Sunday), local day, offset, and
  `is_dst`.
- `rules_local_to_utc` returns:
  - `RULES_TIME_UNIQUE` when the wall time maps to one UTC instant;
  - `RULES_TIME_NONEXISTENT` for the skipped spring-forward hour (`utc` uses `std_offset_s`, `alt_utc` uses
    `dst_offset_s`);
  - `RULES_TIME_AMBIGUOUS` for the repeated fall-back hour (`utc` is the earlier instant, `alt_utc` is the
    later instant);
  - `RULES_TIME_INVALID` for out-of-range dates, times, or invalid zone rules.

## Cadence and channel order

Each channel has a `rules_cadence_set`: `max_per_day`, preferred local `pref_hour`/`pref_minute`,
`quiet_weekdays` bitmask (bit 0 Monday .. bit 6 Sunday), `lead_s` before `event_start_utc`, `forbid_prices`,
`order_rank` (0 unordered, 1..16 lower goes first), and `min_gap_s` after the preceding ordered channel.

`rules_schedule_post` computes the target local day from `event_start_utc - lead_s` (clamped to at least
`approved_utc`) and searches backward down to the approval day for the latest free day at the preferred local
time. It enforces:

- `due_utc >= approved_utc` and `due_utc <= event_start_utc` (`RULES_REFUSE_TOO_LATE`);
- not a quiet weekday or quiet date (`RULES_REFUSE_QUIET_DAY`);
- day post count for the channel below `max_per_day` (`RULES_REFUSE_CADENCE_LIMIT`);
- minimum gap from earlier-ranked channels and no conflict with later-ranked channels already scheduled for
  the same `event_id` (`RULES_REFUSE_CHANNEL_ORDER`, or `RULES_REFUSE_TOO_LATE` when shifting past event start).

`rules_quiet_at` says since when a local day is quiet for a channel: the place in the log of the entry that made it so, the later one when
the date and the weekday are both quiet, and 0 when the day is not quiet. A cadence stored again with the same quiet weekday keeps its place.

When a day is quiet or full and no earlier free day exists, the first refusal reason encountered is returned.
`rules_post_reject_reason` maps `RULES_REFUSE_QUIET_DAY`, `RULES_REFUSE_RESTRICTED_TERM`, and
`RULES_REFUSE_CADENCE_LIMIT` to `EDITORIAL_POST_REJECT_*` constants.

## Restricted terms and prices

- All text and term inputs are strictly validated as RFC 3629 UTF-8 before any search. Invalid UTF-8 always
  returns `RULES_REFUSE_INVALID_UTF8` with `term_len == 0` and never reports a term or price match.
- Restricted terms match whole words only (boundaries are start/end of text or any non-word codepoint; word
  codepoints are ASCII `A-Z`, `a-z`, `0-9`, `_`, and Cyrillic `U+0400..U+04FF`).
- Case folding covers ASCII `A-Z` and Cyrillic `U+0410..U+044F`. Characters outside those ranges (such as
  `U+0401`/`U+0451`) are compared unchanged.
- `rules_check_text` scans left-to-right and reports the first matching position (longest term on ties at the
  same offset), copying the stored term bytes into `rules_text_answer.term`.
- `rules_check_prices` detects digits (`[0-9]+([.,][0-9]+)?`) preceded or followed (with optional space, tab,
  or NBSP) by a currency token from: euro sign (`€`), `EUR`, `BGN`, `lv`/`lv.`, or Cyrillic `лв`/`лв.`
  (case-insensitive, whole-token boundaries). `rules_check_post_text` enforces the price check only when the
  channel has `forbid_prices == 1`.

## Weekly batch rule

`rules_apply_week_batch` sets or clears one channel's `week_batch` flag (channel 1..16, enabled 0 or 1). Enabling
requires a valid zone rule (`RULES_REFUSE_NO_ZONE`); clearing always succeeds. `rules_week_batch_enabled` reads it.
`rules_setup_sum` is a short sum of every rule a person set for one event on one channel: cadence, quiet dates in any order, weekly batch, a time of
its own, and the planning window and late limit that the caller hands in. It is never all zero and never stored.
`rules_week_day` converts a UTC second through `rules_local_day` and returns the Monday local day number of its
week, so a daylight-saving change inside a week keeps one week number. `rules_channel_lead_s` returns the channel
cadence `lead_s` or 0 when no cadence is configured.

## Catalog and selector

- `editorial_rules_module` (directory `editorial_rules` avoids colliding with `systems/money/books/rules`) exposes
  selector `editorial.rules` (`rules_state`, 18,864 bytes) with no handlers and no reads.
- It folds `editorial.rule_zone_set`, `editorial.rule_cadence_set`, `editorial.rule_quiet_date_set`,
  `editorial.rule_quiet_date_removed`, `editorial.rule_term_added`, `editorial.rule_term_removed`,
  `editorial.rule_slot_set`, `editorial.rule_slot_removed`, and `editorial.rule_week_batch_set`, validating reserved
  bytes and tail lengths before calling `rules_apply_*`.
- `rules_fold` dispatches one stored record through the same fold handlers.
- `rules_post_text_req` remains an in-memory call struct used by `posts` when checking approval text through its
  read of `editorial.rules`.

## Files

- `rules.h` — public types, capacities, refusal codes, module descriptor, and entry functions.
- `src/rules_internal.h` — internal declarations shared by `src/*.c`.
- `src/editorial_rules_glue.c` — `editorial_rules_module` and selector fold thunks.
- `src/rules_on.c` — fold handlers and `rules_fold`.
- `src/rules_quiet.c` — since which place in the log a local day is quiet for a channel.
- `src/rules_time.c` — local time and wall-time matches; the calendar arithmetic is `shared/posting_zone`.
- `src/rules_state.c` — state initialization, setting folds, and selectors.
- `src/rules_cadence.c` — cadence and channel-order scheduling.
- `src/rules_utf8.c` — strict UTF-8 decoding, case folding, and word boundaries.
- `src/rules_terms.c` — restricted-term matching and post text checks, and the posting reason for a refusal of the rules.
- `src/rules_price.c` — currency price pattern detection.
- `tests/` — `rules_time_test.c`, `rules_cadence_test.c`, `rules_terms_test.c`, `rules_price_test.c`,
  `rules_capacity_test.c`, `rules_week_test.c`, `rules_refusal_state_test.c`, `rules_refusal_term_test.c`,
  `rules_refusal_fold_test.c`, `rules_refusal_fold_payload_test.c`, `rules_refusal_time_test.c`,
  `rules_refusal_localtime_test.c`, `rules_refusal_query_test.c`, `rules_refusal_schedule_test.c`, and
  `rules_fuzz.c`.
