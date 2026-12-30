# mix.sold

The module of `trade.mix` that tells the rest of Trade what each night sold per product: it emits `mix.night_sold`
(feature plan R-5, F513). `recipes` folds it (F522), so stock use follows sales without reading the receipt rings.

## Selector `mix.sold` (1,040 bytes)

A ring of 64 nights, slot `night % 64`, each 16 bytes: `night`, `pending` (lines came in since the last emission),
`final_sent`, and `sent_s` (the time of the last emission). Then `wake_s` (the clock ask still pending), and three counters:
`dropped` (a pending night pushed out of its slot by a night 64 later), `sent`, and `capped` (a night with more than 256
products, sent with the first 256; `recipes` then says that the night is incomplete).

| Fold | Effect |
|---|---|
| `mix.put_receipt_lines` | the night's slot is taken (a different night in it is dropped) and marked pending |
| `mix.night_sold` (its own) | the slot is no longer pending, `sent_s` is the event time, `final_sent` when final |
| `rt.started`, `clock.tick` | `wake_s` = 0 |
| `clock.wake` | `clockwake_fold` |

## When a night is sent

- A pending night is due 60 seconds after its last emission (`MIX_SOLD_QUIET_S`). A night never sent is due at once. So a
  night is sent at most once a minute, also during a back-fill.
- A night that is not pending and not yet sent final is due when it turns final. That is the start of the next night
  (`eutime_night_start_utc(night + 1)`), as for Money's night figures.
- `final` is 1 when the emission is at or after that time. A change after that sends the night again, still final.

On each clock tick the handler sends the earliest due night, if any, then asks for the next tick (rule M2). The ask
comes from `mix_sold_need` on the state the step leaves: one second when a night is already due, otherwise the seconds
until the earliest due time, at most an hour. New lines ask for a tick (rule M9), and so does the start (M7). A refused
step asks again in 60 seconds.

## What a night holds

The sums come from `mix.book` (`mix.sales`). They cover every receipt row of the night with lines and status normal,
and each line still in the line ring. Tip lines are left out, and so are items without a POS id (inventory numbers the
menu does not know). Each product's `cents` is the sum of its line totals. Its `quantity_milli` is saturated at the
`int32_t` range. Records follow the menu's item order, at most 256.

## Files

| File | Content |
|---|---|
| `mix_sold.h` | the state, the module, the clock probe, `mix_sold_need` |
| `src/mix_sold_book.c` | the folds, the due times, the pick and the need |
| `src/mix_sold_sum.c` | the sums of one night and the emission |
| `src/mix_sold_on.c` | the handlers |
| `src/mix_sold_glue.c` | the tables, reads and the emit helper |
| `tests/mix_sold_book_test.c` | folds, due times, finality, the slot rule and the wake |
| `tests/mix_sold_glue_test.c` | the module's fold rows of `mix.put_receipt_lines` and `mix.night_sold`, each a stored record with a tail, reach the book |
| `tests/mix_sold_tick_test.c` | the module in the bench: a due night's records, a final night, a quiet night's ask, the ask after new lines |
