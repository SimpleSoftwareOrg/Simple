# recipes.sold

The fold module that keeps R-5's sales per night for Trade's `recipes` subsystem (feature plan R-7, F522). It folds
`mix.night_sold` (lane B's `mix.sold`, F513) through a bound slot: `recipes.sold` is in the `recipes` subsystem and the kind
in `mix`, so `trade_system` binds slot 0 (`RECIPES_SOLD_BIND_NIGHT_SOLD`) to `MIX_NIGHT_SOLD`. It has no handlers and emits
nothing.

## `recipes.sold`

| Part | Size | Content |
|---|---|---|
| `nights` | 400 × 2,056 B | a ring: night `n` (days since 1970) lives in slot `(n − 10957) mod 400`; each slot holds `night`, `count`, `final` and up to 256 `trade_drain_sold` rows (`product` = the POS id, `quantity_milli`) |
| `kept`, `stale`, `refused` | 3 × 4 B | folds kept; older nights refused because their slot holds a later night; broken events |
| `latest` | 4 B | the latest night kept |

822,416 bytes. Each `mix.night_sold` is the whole night per product, so a fold replaces the night (its lines past
`count` are cleared). Cents are not kept: the drain needs quantities only. A night before 2000-01-01 or after
2099-12-31, a count above 256 or a tail not `count × 16` bytes counts in `refused`.

The book shows the 400 nights up to `latest`: `recipes_sold_oldest(book)` is `latest − 399` (0 for an empty book), and
`recipes_sold_night_of(book, night)` gives a night from `oldest` on when its slot holds it, else NULL, so a night older
than that is not shown even while its slot still holds it. `recipes_sold_slot(night)` gives the slot, or 400 for a night
before 2000.

Older nights are not lost: every `mix.night_sold` stays in the log, and a replay rebuilds the ring as it was at any point.
No tool reads sales older than the ring yet.

| File | Pins |
|---|---|
| `tests/recipes_sold_test.c` | the module by value, replacing a night, the ring of 400, the window of `latest`, stale and broken nights, a night of 256 products |
| `tests/recipes_sold_fuzz.c` | any sequence of folds keeps every slot's night in its own slot, its count at most 256 and the rows past it zero, and shows no night older than the window |
