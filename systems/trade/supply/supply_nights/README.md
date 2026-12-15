# supply.nights

The fold module of Trade's `supply` subsystem that keeps what each night drained (feature plan R-7 and R-8, F525). It folds
`recipes.night_drained`, emitted by `recipes.drained` in the `recipes` subsystem, through a bound slot: `trade_system` binds
slot 0 (`SUPPLY_NIGHTS_BIND_DRAINED`) to `RECIPES_NIGHT_DRAINED`. It has no handlers and emits nothing.

## `supply.nights`

| Part | Size | Content |
|---|---|---|
| `nights` | 256 × 2,072 B | a night (days since 1970), its `count` and `flags`, `gross_cents`, `entries_milli` and up to 128 stock lines (`stock`, `unit`, `amount_milli`) |
| `count`, `kept`, `stale`, `refused` | 4 × 4 B | nights held, sendings kept, sendings older than every kept night when the book is full, broken sendings |

530,448 bytes. A sending replaces its night's lines: the latest sending wins. When 256 nights are held, a new night takes
the place of the oldest one if it is later; otherwise it counts in `stale`. Lines past 128 are cut and the night is flagged
`SUPPLY_NIGHT_CAPPED` (2) beside the sender's `RECIPES_DRAINED_PARTIAL` (1). `supply_nights_find(book, night)` gives a held
night or NULL, `supply_nights_oldest(book)` the oldest held night (0 when empty).

| File | Pins |
|---|---|
| `tests/supply_nights_test.c` | the module by value, the latest sending kept, lines past 128 cut and flagged, a full book dropping its oldest night, a malformed sending refused |
