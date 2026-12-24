# mix.backfill

The module of `trade.mix` that answers `backfill_sales_lines` (tool 5, feature plan R-5, F515). It asks Outside to read
the receipt lines of past nights again from the point of sale: it emits `mix.backfill_wanted`, which the club routes to
Outside, where `icash.sync` folds it and reads the window in the background (one call every 6 s, never while an event
runs). `get_sales_status` (`mix.status`) shows the window asked and how many of its nights have lines.

## The tool

Arguments `from_date` and `to_date` (the old `from` and `to` are still read), both required, nights as YYYY-MM-DD (Money's nights: `eutime_night` with base offset 7,200,
`MIX_SALES_UTC_OFFSET_S`), nothing else. The answer, when the request is kept:

`Asked to read the receipt lines of 2026-09-14 to 2026-12-13 (91 nights) again. It runs in the background, one call every
6 s, never during an event; get_sales_status shows the progress.`

Refusals (an error reply and no `mix.backfill_wanted`):

| Case | Text after `Failed: ` |
|---|---|
| a malformed date, or one outside 2000-01-01..2099-12-31 | `from_date: give a night as YYYY-MM-DD.` (or `to_date: ...`) |
| `from_date` or `to_date` missing | `from_date: required.`, `to_date: required.` |
| another argument | `unknown argument: <name>.` |
| `from_date` after `to_date` | `from_date: must not be after to_date.` |
| more than 92 nights (`MIX_BACKFILL_NIGHTS_MAX`) | `from_date and to_date: at most 92 nights.` |
| `to_date` is the night of the call's time or later | `to_date: that night is not over yet.` |
| a caller other than a person (a service reader, a log-mode caller) | `only a person may ask for a backfill.` |
| arguments longer than 1,024 bytes | `the arguments are too long.` |
| the call's time is not known | `the time is not known.` |
| a malformed envelope, no scratch | `the backfill is not available.` |

Any person may ask today. Owner-only gating waits for lane D's roles; when they exist this check moves to them.
Other tools are left to `mix.status` and `mix.views`: this module emits nothing for them.

## Selector `mix.backfill` (24 bytes)

| Offset | Field | Meaning |
|---|---|---|
| 0 | `asked_us` i64 | the event time of the last request |
| 8 | `from_night` i32 | its first night |
| 12 | `to_night` i32 | its last night |
| 16 | `requests` u32 | requests folded, saturated |
| 20 | `reserved` u32 | 0 |

It folds its own `mix.backfill_wanted`. A stored record whose window is not 1..92 nights inside 2000..2099
(`mix_backfill_nights_in` gives 0) is left out, so the selector always holds a valid window or none.

## Files

| File | Content |
|---|---|
| `mix_backfill.h` | the selector, the state, the scratch, `mix_backfill_nights_in` |
| `src/mix_backfill_on.c` | the checks, the argument reader, the emission and the reply |
| `src/mix_backfill_args.c` | the arguments and the window rules |
| `src/mix_backfill_book.c` | the fold and `mix_backfill_nights_in` |
| `src/mix_backfill_glue.c` | the tables and the emit helpers |
| `tests/mix_backfill_bench.*` | the bench: the module alone in `trade.mix` |
| `tests/mix_backfill_ask_test.c` | the answer by value, every refusal, 92 nights against 93, the running night, callers, other tools |
| `tests/mix_backfill_book_test.c` | the layout by value, folds of requests, stored windows out of bounds, `mix_backfill_nights_in` |
