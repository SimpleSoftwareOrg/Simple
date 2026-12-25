# recipes.keep

The fold module of Trade's `recipes` subsystem (feature plan R-7, F521). It keeps the recipe book and a copy of the POS menu
in one selector, `recipes.book`. It has no handlers and emits nothing.

## Inputs

| Kind | From | Fold |
|---|---|---|
| `recipes.recipe_set` | `recipes.ask` | sets or replaces the product's recipe; a short or long tail, a part with stock 0, an amount outside 1..10,000,000 or a stock twice counts in `refused`; a full book counts in `recipes_full` |
| `recipes.recipe_dropped` | `recipes.ask` | removes the product's recipe, if any |
| `recipes.size_set` | `recipes.ask` | sets or replaces the stock item's size; an unknown unit or a size outside 1..100,000,000 counts in `refused`, a full table in `sizes_full` |
| `pos.put_item` | Outside's iCash pulls (routed in F512) | the item by `pos_id`: its first four groups and its status (0 on sale, 1 deleted) |
| `pos.put_item_name` | the same | the item's name, by `pos_id`; an unknown item is skipped |
| `pos.put_category_name` | the same | the category's name, by group |
| `supply.article_set` | `supply.ask`, through slot 0 (`RECIPES_KEEP_BIND_ARTICLE`, bound by `trade_system`) | links the product the article names to the article, when its unit is the piece, or in either unit when it names an item of its own (below); any other article loses its link; a full table counts in `links_full` |

## `recipes.book`

| Part | Size | Content |
|---|---|---|
| `recipes` | 512 × 72 B | `trade_drain_recipe`, sorted by product, so `trade_drain_run` takes them as they are (F522) |
| `sizes` | 256 × 12 B | `trade_drain_size`, sorted by stock |
| `items` | 512 × 80 B | the menu copy: `pos_id`, four groups, their count, status, name (at most 55 bytes of whole letters and a NUL) |
| `categories` | 64 × 60 B | group and name, cut like an item name |
| `links` | 512 × 96 B | `stock`, `pack_milli`, the supplier's `eik`, the article's `code`, `unit` and `name`, in the order first linked; one per supplier and code |
| counters | 10 × 4 B | the four counts, `recipes_full`, `sizes_full`, `menu_full` (items and categories), `refused`, `link_count`, `links_full` |

133,928 bytes. Each table but `links` is kept sorted by its first field with binary search, insert and remove (`src/recipes_keep_span.c`). A
count above its table is read as the table's size. A stock item is an item with a group whose category name starts with
`Stock: ` (`recipes_book_is_stock`). `recipes_book_users` counts the recipes that use a stock item.

## Products that drain themselves (F526)

A product without a recipe that a supplier article names drains itself, one piece a sale: a bottle of beer is bought in cases of 24
and sold as it is, so it needs neither a recipe nor a second stock item on the POS. `recipes_book_link` gives the first article
linked to a product. It gives none when the product has a size in ml, because then its stock is measured in ml.

A recipe part may name a supplier article's stock id in place of a stock item of the POS: a bottled drink (`0.4` pieces of a
tonic for a long drink), or an item of its own, which the POS does not have. An item of its own takes an id of
`RECIPES_KEEP_OWN_STOCK_MIN` (1,000,000,000) or more, far above the POS ids, chosen by who enters the article, and its article may
be in ml or in pieces: a keg of 20,000 ml, a bottle of sparkling wine of 750 ml. `recipes_book_pack` gives the size of a stock id:
the one set with `set_stock_size`, else the pack of its first article. `recipes_book_tables` adds that size for every part of the
recipes it takes. Nothing new is logged: the recipe, the drained stock and the article meet at the same number.

`recipes_book_tables` makes the input of `trade_drain_run` for one night: the recipes of the products it sold, and for a
product without one, when it is linked, a recipe of one piece of itself, with the article's pack as its size unless one is set. A
recipe always wins, also an empty one. `own_count` counts the products that drain themselves. `recipes.ask` and
`recipes.drained` both drain by it, so the tools and the restock reports agree.

Not folded yet: `pos.pull_complete` (an item gone from the POS stays until it is put again as deleted), `pos.put_category`.

| File | Pins |
|---|---|
| `tests/recipes_keep_test.c` | sizes by value, the menu copy, cut names, stock categories, set, replace, drop, every refusal, full tables, counts beyond the tables, links set, named, moved and removed, a product in ml, the tables of a night, an item of its own |
| `tests/recipes_keep_fuzz.c` | any sequence of the seven folds keeps the tables sorted with keys above 0, one link per article, the names ended, and the book accepted by `trade_drain_run` |
