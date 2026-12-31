# mix.free

The module of `trade.mix` that keeps the free entrances entered by hand for each night. `mix.attend` emits `mix.free_set`
and reads this selector (`mix.free`, 229,392 bytes) to add them to `list_sales_attendance` and `list_sales_nights`.

## Rules

- Selector `mix.free` holds up to 1,024 nights (`MIX_FREE_NIGHTS`). Each row keeps `set_us`, `night`, `people` (0..2,000),
  and the cleaned `reason` (at most 200 bytes, NUL-terminated in 208 bytes).
- Setting `people` to 0 takes the entry back while keeping the night's slot as a tombstone, so an older replayed event
  cannot bring it back; when all 1,024 slots are taken, a new night replaces the zeroed slot with the oldest `set_us`.
- The newest origin time (`head->time_us`) wins; a tie goes to the later delivery. An untimed event (`INT64_MIN`) is the
  oldest.
- A malformed event (night out of 10,957..47,481, people above 2,000, reason above 200 bytes, non-zero reserved byte,
  or wrong tail length) is ignored.
- A new night past 1,024 is refused by `mix.attend` and counted in `dropped` on fold.

## Files

| File | Content |
|---|---|
| `mix_free.h` | the book, its layout pins, the lookups (`mix_free_night_of`, `mix_free_people_on`, `mix_free_has_room`) and the module |
| `src/mix_free_part.h` | internal fold declaration |
| `src/mix_free_book.c` | the lookups and the fold of `mix.free_set` |
| `src/mix_free_glue.c` | the fold thunk, selector and module declaration |
| `tests/mix_free_book_test.c` | layout pins, set/replace/clear, replay order, untimed facts, malformed events, 200-byte reason, full table |
