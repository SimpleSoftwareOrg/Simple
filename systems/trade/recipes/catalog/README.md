# trade.recipes catalog

The catalog of the `recipes` subsystem of `trade` (system 5, slot 2; feature plan R-7, F521). Scope 2, kinds from 8,192.

| Index | Entry | Border | Use |
|---|---|---|---|
| 0 | `recipes.recipe_set` | internal | a product's recipe, emitted by `recipes.ask` (`set_recipe`), folded by `recipes.keep` |
| 1 | `recipes.recipe_dropped` | internal | a product's recipe removed (`remove_recipe`) |
| 2 | `recipes.size_set` | internal | a stock item's bottle or pack size (`set_stock_size`) |
| 3 to 7 | `clock.tick`, `call.asked`, `call.reply`, `declare.row`, `clock.wake` | library | the tool plumbing, as in `trade.mix` |
| 8 | `recipes.night_drained` | external (F525) | what one night drained, emitted by `recipes.drained`, folded by `supply.nights` in the `supply` subsystem |

## `recipes.recipe_set`

Fixed part, 8 bytes (`recipes_recipe_set`): `product` u32 1..4,294,967,295 (the POS id), `count` u8 0..8 (the tail count),
`reserved` u8[3] zero. Tail: `count` records of 8 bytes (`recipes_part`): `stock` u32 1..4,294,967,295 (the POS id of a stock
item) and `amount_milli` i32 1..10,000,000 (millilitres or pieces times 1,000, so at most 10,000). A count of 0 is a product that
uses no stock: it is no longer "sold without a recipe". The parts' unit is the stock item's size unit.

## `recipes.recipe_dropped`

4 bytes: `product` u32 1..4,294,967,295.

## `recipes.size_set`

12 bytes (`recipes_size_set`): `stock` u32 1..4,294,967,295, `unit` u8 1 ml or 2 piece, `reserved` u8[3] zero, `size_milli` i32
1..100,000,000 (the bottle in ml or the pack in pieces, times 1,000).

## `recipes.night_drained`

Fixed part, 32 bytes (`recipes_night_drained`): `night` i32 10,957..47,481 (days since 1970, 2000-01-01 to 2099-12-31),
`count` u16 0..256 (the tail count), `flags` u8 0..1 (1 `RECIPES_DRAINED_PARTIAL`: the drain could not be computed and the
tail is empty, or the night has the most products `mix.night_sold` carries and others may be missing), `reserved` u8 zero, `gen` u32 and `settled_gen` u32 (the sender's change counts), `gross_cents` i64 (the
night's sales), `entries_milli` i64 (the quantity of the products in the menu category "Вход", times 1,000). Tail: `count`
records of 16 bytes (`recipes_drained_stock`): `stock` u32 1..4,294,967,295, `unit` u8 0..2 (none, ml, piece), `reserved`
u8[3] zero, `amount_milli` i64. A night may be sent again: the latest sending holds.

## Tools (`recipes_table`, `src` `recipes_table.c`)

| Row | Tool | Annotations |
|---|---|---|
| 0 | `list_recipes` | read-only |
| 1 | `get_recipe` | read-only |
| 2 | `set_recipe` | idempotent |
| 3 | `remove_recipe` | destructive, idempotent |
| 4 | `set_stock_size` | idempotent |
| 5 | `list_missing_recipes` | read-only (F522) |
| 6 | `get_stock_drain` | read-only (F522) |

`recipes.lock` is written by `python3 -I -B tools/evlock.py write systems/trade/recipes/catalog`. Tests: `recipes_lock_test`
(layout and lock), `recipes_entries_test` (kinds, table, tail limits and the value bounds at their edges).
