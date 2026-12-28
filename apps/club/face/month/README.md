# month

Pure package that joins two `calendar.upcoming` reads for the "Nights" month grid block:

- coming events (`calendar_view_upcoming_table`, up to 40 rows)
- past events (`calendar_view_upcoming_table`, up to 20 rows, newest first)

It holds no state, reads no clock, performs no I/O, allocates no memory, and makes no access decisions.

## Table (`month_table`)

Outer shape: `MONTH` (always one row, `id = "month"`).

| Shape, list | Columns | Class |
|---|---|---|
| `MONTH`, outer | `id`, `headline`, `today`, `chosen`, `empty_words` | open |
| `ENTRY`, `entries` | `id`, `day`, `text`, `time`, `state`, `to` (link, thing `night`) | open |
| `TROUBLE`, `troubles` | `id`, `text` | open |

## Rules

- Club day rolls over at 07:00 local time via `words_shown_day(now_utc, VENUE_CALENDAR_UTC_OFFSET_S)`.
- Past events are emitted oldest first (sorted ascending by `day`), followed by coming events in ascending day order; duplicates by `event` keep the `coming` row.
- `headline` counts distinct nights (today or later) in `coming` whose state is not `cancelled`, `draft`, or `hidden`.
- `chosen` is the day of the first non-cancelled coming event from today on, else `today`.
- `empty_words` is `"No event on this day."` when the past read is whole, else `"No event shown for this day. Older nights may be missing."`.
- Failed `coming` sets `headline` to `"The coming nights could not be read just now."` and `chosen` to `today`.
- Failed `past` adds one trouble row `"The earlier nights could not be read just now."`.
- Rows missing `event`, `title`, or `to`, or with `night` outside `1..WORDS_LAST_DAY`, are ignored.

## Bounds

- `MONTH_COMING_MAX` (40) caps coming rows; `MONTH_PAST_MAX` (20) caps past rows.
- Every dedup and sort operates strictly inside those 40/20 caps (no unbounded look-ahead or look-back).
- Stack frames stay well below 512 bytes by separating `month_coming_summary` and the 20-entry past buffer.
