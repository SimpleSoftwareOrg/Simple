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
| `AFTER`, `after` | `id`, `text`; no row or one | open |
| `LATER`, `nights` in `after` | `id`, `text`, `day`, `time`, `to` (link, thing `night`) | open |

## Rules

- Club day rolls over at 07:00 local time via `words_shown_day(now_utc, VENUE_CALENDAR_UTC_OFFSET_S)`.
- Coming rows are collected once into a sorted array of up to 40 `(place, day)` slots (8 bytes each); headline, chosen day, duplicate checks and merging all use that array.
- Past rows are collected once into a sorted array of up to 20 `(place, day)` slots. Duplicate checks compare `event` words only when two rows share the same `day`; duplicates keep the `coming` row.
- Output entries are produced by merging the two sorted arrays in ascending `day` order; on the same day the `past` entry is emitted first. A running coming event dated before the latest past event is never dropped.
- `headline` counts distinct nights, one that still runs from the day before included, in `coming` whose state is not `cancelled`, `draft`, or `hidden`.
- `chosen` is the day of the first non-cancelled coming event, one that still runs from the day before included, else `today`.
- `empty_words` is `"No event on this day."` when the past read is whole, else `"No event shown for this day. Older nights may be missing."`.
- Failed `coming` sets `headline` to `"The coming nights could not be read just now."` and `chosen` to `today`.
- Failed `past` adds one trouble row `"The earlier nights could not be read just now."`.
- The grid names only the nights of the month it shows. `after` holds the `coming` nights after the month of `chosen`, under the words "After December"; without such a night there is no row.
- Rows missing `event`, `title`, or `to`, or with `night` outside `1..WORDS_LAST_DAY`, are ignored.

## Bounds

- `MONTH_COMING_MAX` (40) caps coming rows; `MONTH_PAST_MAX` (20) caps past rows.
- `month_collect_coming` scans `ask->coming` once; `month_compute_head` scans the collected array once.
- `month_event_in` stops once `items[index].day > day` and reads the `event` cell only when `items[index].day == day` (at most 40 checks within `coming`, 20 within `past`, and 40 against `coming` per past row).
- `month_merge_entries` emits at most 60 entries in a single linear merge pass.
- Stack frames stay below 512 bytes: the 40-slot coming array lives in `month_fill_present`, the 20-slot past array lives in `month_emit_with_coming`, and the 64-byte headline buffer lives in `month_finish_header`.
