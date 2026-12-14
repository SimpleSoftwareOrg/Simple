# trade.drain

The pure arithmetic of R-7 (task F520): products sold times their recipes give the stock drained, per stock item, in
thousandths of a millilitre or of a piece, and in whole bottles or packs with the remainder. It has no catalog, no state,
no I/O and calls no other module. The `recipes` module (F521, F522) calls it for one night, and adds nights for a range.

| Part | Content |
|---|---|
| package | `systems/trade/recipes/trade_drain`, C prefix `trade_drain` |
| header | `trade_drain.h` |
| functions | `trade_drain_run`, `trade_drain_add`, `trade_drain_clear` |
| results | `TRADE_DRAIN_OK` 0, `TRADE_DRAIN_ARG` 1, `TRADE_DRAIN_OVERFLOW` 2, `TRADE_DRAIN_FULL` 3 |
| units | `TRADE_DRAIN_UNIT_NONE` 0 (no size), `TRADE_DRAIN_UNIT_ML` 1, `TRADE_DRAIN_UNIT_PIECE` 2 |

## Input

| Table | Row | Limit | Refused with `ARG` |
|---|---|---|---|
| recipes | `product`, `count`, `parts[8]` of `stock`, `amount_milli` (the amount of one product, in thousandths) | 512 | product 0, a second recipe of one product, `count` above 8, a part with stock 0, an amount below 1, one stock twice in a recipe |
| sizes | `stock`, `unit`, `size_milli` (a bottle or a pack) | 256 | stock 0, a unit other than 1 or 2, a size below 1, a second size of one stock |
| sold | `product`, `quantity_milli` (negative for a refund) | 256 | product 0 |

A table with rows but no pointer is refused; a table of 0 rows may have none. Sold rows of one product add up.

## Output

- `lines`, at most 256, sorted by stock: one for every stock that a recipe part of a sold product names, even when its
  sum is 0. `amount_milli` is the drained amount. With a size, `sized` is true, `unit` and `size_milli` are the size's and
  `whole` and `rest_milli` split the amount. Without a size `sized` is false and `unit`, `size_milli`, `whole` and
  `rest_milli` are 0.
- `unrecipied`, at most 256, sorted by product: the products sold without a recipe, with their summed quantity. A recipe
  of 0 parts is a recipe: its product drains nothing and is not listed.

## Rules

1. Each sold row and recipe part gives the exact product `quantity_milli × amount_milli`, in millionths. It always fits
   in 64 bits.
2. Per stock, the positive products and the negative products are summed apart. Each sum must stay within
   `INT64_MAX` in size, or the run is `OVERFLOW`. So the result never depends on the order of the rows, and no partial
   sum can overflow.
3. The net sum in millionths is rounded once per stock to thousandths, to the nearest, a half away from zero:
   500 millionths are 1 thousandth, 499 are 0, −500 are −1.
4. `whole` is the amount divided by the size rounded down (toward minus infinity), and `rest_milli` is what remains, so
   `0 ≤ rest_milli < size_milli` always holds. A net refund of 100 ml from 700 ml bottles is `whole` −1, rest 600 ml.
5. A run checks all its input first (`ARG`), then makes room for every line (`FULL` when more than 256 stocks are
   named), then sums (`OVERFLOW`). Any result but `OK` leaves the output empty. A run empties the output first.

## Adding ranges

`trade_drain_add(output, other)` adds `other` into `output`, for a range of nights in time order:

- lines of one stock add their amounts, and the quantities of one unrecipied product add up; the rows stay sorted;
- the later size wins: a sized line of `other` gives its size to the sum, an unsized one keeps the size of `output`;
- `whole` and `rest_milli` are taken again from the summed amount and the size, for every line;
- `other` may be `output` itself (the sum doubles it).

Stored values may be anything, so both outputs are checked first: counts at most 256, rows strictly ascending with
no zero id, a sized line with unit 1 or 2 and a positive size, an unsized line with unit and size 0. Otherwise `ARG`.
More than 256 lines or products in the sum are `FULL`, a sum beyond the `int64_t` range is `OVERFLOW` (`FULL` is
reported first). On any result but `OK` nothing changes.

The sum of rounded nights may differ from one run over all their rows by at most 1 thousandth per stock and night. With
whole quantities (multiples of 1000) it is exact.

## Tests

| File | Content |
|---|---|
| `tests/trade_drain_run_test.c` | runs by value: one and eight parts, a recipe of no parts, refunds, a net refund, unsized and piece stocks, rounding at a half, products without a recipe |
| `tests/trade_drain_refuse_test.c` | every `ARG` case; 512 recipes, 256 sizes and 256 sold rows taken, one more refused |
| `tests/trade_drain_limit_test.c` | 256 stocks taken, 257 `FULL`; sums exactly at `INT64_MAX` and `−INT64_MAX` and one millionth past them; the fixed values of results and units |
| `tests/trade_drain_add_test.c` | sums, order, sizes, self-add, two nights against one run, `FULL`, `OVERFLOW` at the limits, refused outputs; nothing changes on a refusal |
| `tests/trade_drain_property_test.c` | 2,800 generated cases against the model, and that the cases reach every result |
| `tests/trade_drain_fuzz.c` | the same check on libFuzzer input |
| `tests/trade_drain_model*.c`, `trade_drain_kit.*` | the model in standard C and the test kit |

The model (`trade_drain_model_expect.c`) sums magnitudes in unsigned 64 bits, rounds by `(magnitude + 500) / 1000`, and
splits a negative amount by a ceiling division. For each case the check asks: the same result and output as the
model; the same again with the recipes, sizes and sold rows in reverse order; an output emptied on a refusal; and for a
valid case, the two halves of the sold rows run apart and added give the one run exactly with whole quantities, and
within 1 thousandth per stock otherwise. Invalid values are drawn rarely, one field at a time, so most loose cases
fail on one rule only.

A local repeatable fuzz run: `setarch -R <trade_drain_fuzz__bin> -seed=1 -runs=200000 -reload=0` from a scratch
directory, with `-artifact_prefix=<scratch>/`.
