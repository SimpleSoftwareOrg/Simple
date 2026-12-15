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

## `recipes.book`

| Part | Size | Content |
|---|---|---|
| `recipes` | 512 × 72 B | `trade_drain_recipe`, sorted by product, so `trade_drain_run` takes them as they are (F522) |
| `sizes` | 256 × 12 B | `trade_drain_size`, sorted by stock |
| `items` | 512 × 80 B | the menu copy: `pos_id`, four groups, their count, status, name (at most 55 bytes of whole letters and a NUL) |
| `categories` | 64 × 60 B | group and name, cut like an item name |
| counters | 8 × 4 B | the four counts, `recipes_full`, `sizes_full`, `menu_full` (items and categories), `refused` |

84,768 bytes. Each table is kept sorted by its first field with binary search, insert and remove (`src/recipes_keep_span.c`). A
count above its table is read as the table's size. A stock item is an item with a group whose category name starts with
`Stock: ` (`recipes_book_is_stock`). `recipes_book_users` counts the recipes that use a stock item.

Not folded yet: `pos.pull_complete` (an item gone from the POS stays until it is put again as deleted), `pos.put_category`.

| File | Pins |
|---|---|
| `tests/recipes_keep_test.c` | sizes by value, the menu copy, cut names, stock categories, set, replace, drop, every refusal, full tables, counts beyond the tables |
| `tests/recipes_keep_fuzz.c` | any sequence of the six folds keeps the tables sorted with keys above 0, the names ended, and the book accepted by `trade_drain_run` |
