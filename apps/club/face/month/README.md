# month

Pure package that joins two `calendar.upcoming` reads and an optional `calendar.line_up_due` read for the "Nights" month grid block:

- coming events (`calendar_view_upcoming_table`, up to 40 rows)
- past events (`calendar_view_upcoming_table`, up to 20 rows, newest first)
- optional `due` events (`calendar_view_line_up_due_table`, up to 40 rows, owners only)

It holds no state, reads no clock, performs no I/O, allocates no memory, and makes no access decisions.

## Table (`month_table`)

Outer shape: `MONTH` (always one row, `id = "month"`). Every column is a fact and of the open class; the words stand in `apps/club/face/blocks/month.json`.

| Shape, list | Facts |
|---|---|
| `MONTH`, outer | `id`, `coming`, `coming_cut`, `due`, `today_day`, `chosen_day`, `past` (`whole`, `cut`, `unread`) |
| `ENTRY`, `entries` | `id`, `title`, `day`, `at` (clock), `state`, `due`, `to` (link, thing `night`); short column names, and `title` of an earlier night cut after a word at 40 letters, because 60 rows have to fit into one block |
| `LATER`, `later` | the same, only the coming nights after the month of `chosen_day`; `title` is cut after a word at 40 letters |

## Rules

- Club day rolls over at 07:00 local time via `words_shown_day(now_utc, VENUE_CALENDAR_UTC_OFFSET_S)`.
- Coming rows are collected once into a sorted array of up to 40 `(place, day)` slots (8 bytes each); the count, the chosen day, duplicate checks and merging all use that array.
- Past rows are collected once into a sorted array of up to 20 `(place, day)` slots. Duplicate checks compare `id` only when two rows share the same `day`; duplicates keep the `coming` row.
- Output entries are produced by merging the two sorted arrays in ascending `day` order; on the same day the `past` entry is emitted first. A running coming event dated before the latest past event is never dropped.
- `coming` counts distinct nights, one that still runs from the day before included, in `coming` whose state is not `cancelled`, `draft`, or `hidden`.
- `chosen_day` is the day of the first non-cancelled coming event, one that still runs from the day before included, else `today_day`.
- `past` is `cut` when older nights are left out, by the read or by the bound here.
- Failed `coming` leaves `coming` and `coming_cut` out (not known) and sets `chosen_day` to `today_day`. A `due` that was not asked or failed leaves `due` out.
- Failed `past` gives `past = unread`.
- The grid names only the nights of the month it shows; that is why `later` repeats the ones after it.
- Rows missing `id` or `to_night`, or with `night_day` outside `1..WORDS_LAST_DAY`, are ignored.

## Bounds

- `MONTH_COMING_MAX` (40) caps coming rows; `MONTH_PAST_MAX` (20) caps past rows; `MONTH_DUE_MAX` (40) caps due rows (`MONTH_DUE_READ_CAP` = 80 bounds visited rows in `due`, and `MONTH_DUE_SLOTS` = 64 bounds open-addressed hash probes per insert and lookup).
- `month_collect_coming` scans `ask->coming` once; `month_compute_head` scans the collected array once.
- `month_mark_due` inserts up to 40 unique `due` ids into a 64-slot hash table (256 bytes on its own stack frame) and looks up each of up to 40 `coming` rows once, counting distinct marked nights.
- `month_event_in` stops once `items[index].day > day` and reads the `id` cell only when `items[index].day == day` (at most 40 checks within `coming`, 20 within `past`, and 40 against `coming` per past row).
- `month_merge_entries` emits at most 60 entries in a single linear merge pass.
- Stack frames stay below 512 bytes: the 40-slot coming array lives in `month_fill_present`, the 20-slot past array lives in `month_emit_month`, and the 64-slot due table lives in `month_mark_due`.
