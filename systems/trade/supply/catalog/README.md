# trade.supply catalog

The catalog of the `supply` subsystem of `trade` (system 5, slot 3; feature plan R-8, F524). Scope 3, kinds from 12,288.

| Index | Entry | Border | Use |
|---|---|---|---|
| 0 | `supply.supplier_set` | internal | a supplier added or renamed, emitted by `supply.ask` (`set_supplier`), folded by `supply.keep` |
| 1 | `supply.article_set` | external (F526) | one article of a supplier added or changed (`set_article`); folded by `supply.keep`, and in the `recipes` subsystem by `recipes.keep` and `recipes.drained` |
| 2 | `supply.prices_set` | internal | net pack prices of a supplier's articles from a day on (`submit_prices`) |
| 3 to 7 | `clock.tick`, `call.asked`, `call.reply`, `declare.row`, `clock.wake` | library | the tool plumbing, as in `trade.recipes` |

Text fields are zero-padded bytes, not zero-terminated when full. An EIK is 9 or 13 digits.

## `supply.supplier_set`

64 bytes (`supply_supplier_set`): `eik` char[13], `name` char[48], `reserved` u8[3] zero.

## `supply.article_set`

96 bytes (`supply_article_set`): `eik` char[13] (the supplier), `code` char[24] (the supplier's article code, as on its invoices
and price lists), `name` char[48], `unit` u8 1 ml or 2 piece, `reserved` u8[2] zero, `pack_milli` i32 1..100,000,000 (what one
pack holds in that unit, times 1,000: a 0.7 l bottle is 700,000; a crate of 24 is 24,000), `stock` u32 (the POS id of the stock
item it restocks, 0 for none; a product sold as it is bought, such as a bottle of beer, may be named itself; an id of
1,000,000,000 or more is an item of its own, which the POS does not have, for recipes to name: see `recipes.keep`).

## `supply.prices_set`

Fixed part, 24 bytes (`supply_prices_set`): `eik` char[13], `source` u8 1 price list or 2 invoice, `count` u8 0..64 (the tail
count), `reserved` u8 zero, `effective` i32 10,957..47,481 (days from 1970: the years 2000 to 2099), `reserved_tail` u8[4] zero.
Tail: `count` records of 32 bytes (`supply_price_row`): `code` char[24], `net_pack_cents` i32 0..100,000,000 (EUR cents net for
one pack), `vat_permille` u16 0..1,000, `reserved` u8[2] zero.

Invoice prices are not written as `prices_set`: `supply.keep` folds Money's `invoices.lines_set` (routed in as
`trade.foreign` entry 21) as observations of source 2 on the invoice's issue day.

## Tools (`supply_table`, `src` `supply_table.c`)

| Row | Tool | Annotations |
|---|---|---|
| 0 | `list_suppliers` | read-only |
| 1 | `set_supplier` | idempotent |
| 2 | `list_articles` | read-only |
| 3 | `set_article` | idempotent |
| 4 | `submit_prices` | idempotent |
| 5 | `get_prices` | read-only |
| 6 | `get_restock_cost` | read-only (F525, answered by `supply.report`) |
| 7 | `get_contribution` | read-only (F525) |
| 8 | `get_restock_order` | read-only (F525) |

`supply.lock` is written by `python3 -I -B tools/evlock.py --root . write systems/trade/supply/catalog > systems/trade/supply/catalog/supply.lock`.
Tests: `supply_lock_test` (layout and lock), `supply_entries_test` (kinds, table, the tail limit and the value bounds at their
edges).
