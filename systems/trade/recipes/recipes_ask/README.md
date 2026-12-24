# recipes.ask

The tool module of Trade's `recipes` subsystem (feature plan R-7, F521). It reads a `call.asked` with `lib/view/args` and
answers it with one `call.reply` (`lib/view/rows`); a write that holds also emits its fact first.

| Part | Content |
|---|---|
| handles | `call.asked` (`RECIPES_CALL_ASKED`, with its tail: the arguments object) |
| emits | `recipes.recipe_set`, `recipes.recipe_dropped` or `recipes.size_set` (at most 1), then `call.reply` (1) |
| reads | `recipes.book`, `recipes.sold` |
| state | none; scratch `recipes_ask_scratch` (arena 229,376, text 4,096 two `trade_drain_output` and a `recipes_tables`, 283,680 bytes) |
| tool index | the row of `recipes_table`: 0 `list_recipes`, 1 `get_recipe`, 2 `set_recipe`, 3 `remove_recipe`, 4 `set_stock_size`, 5 `list_missing_recipes`, 6 `get_stock_drain` |

## Order of checks

1. A call outside `call.asked`'s ranges is dropped without an answer (the runtime refuses it before).
2. No book, no scratch, a tool of 5 or more, a tail not as long as `args_bytes` or arguments that are not a JSON object:
   `Failed: the recipes are not available.` as an error.
3. Unknown keys first (`unknown argument: <key>.`, the key cut to 64 bytes), then the arguments in the schema's order; the first
   failure is the answer, an error, with a line end.
4. The book's checks: a product on the menu, stock items in a `Stock: ` category with a size or the stock id of a supplier article (its pack is the size), a stock once per recipe, the
   unit given equal to the size's, room in the book (512 recipes, 256 sizes), and no unit change for a stock item recipes use.
5. A write by person 0: `Refused: you are not signed in as a person; nothing was changed.` and no fact. Owner-only writes wait
   for lane D's roles.

Numbers (`amount`, `size`) are a JSON number or a string: up to 6 whole digits and up to 3 decimals, no sign, no exponent.
Ids are POS ids as a number or a string (`argtext_product_id`); `new-N` products are refused.

## Answers

| Tool | Answer |
|---|---|
| `list_recipes` | one line per product in id order: `id \| name \| first category \| recipe`; a stock item shows `stock item, bottle 700 ml`; `missing_only` keeps the non-stock products without a recipe; deleted products are left out; past 24,576 shown bytes the list ends with `More: offset N` |
| `get_recipe` | the head line, then `- 40 ml House gin (201), bottle 700 ml` per part, `Uses no stock.` or `No recipe yet.`; a stock item adds its size and its number of recipes |
| `set_recipe` | `Recipe set: ` and the recipe as `get_recipe` shows it |
| `remove_recipe` | `Recipe removed: ` and the head line |
| `set_stock_size` | `Size set: ` and the head line with the new size |
| `list_missing_recipes` | the nights' head line, then `- id \| name \| category: 5 sold` per product sold with neither a recipe nor a supplier article of its own, or `Every product sold has a recipe.`; when products that drain themselves were left out, a last line says so |
| `get_stock_drain` | the nights' head line, then per `Stock: ` category (in group order) its stock items, `- 201 \| House gin: 800 ml, 1 bottle of 700 ml and 100 ml` or `, no size yet`, and `Total <category>: ... ml and ... pieces`; stock in no `Stock: ` category last, where the products that drain themselves are, in pieces and the packs of their article; the number of products sold with neither a recipe nor an article |

Nights for the last two: `date`, or `from_date` and `to_date` (`YYYY-MM-DD`, at most 400 nights, as the ring of `recipes.sold`; the
old `from`, `to` are still read).
A `date` or `from_date` before the ring's oldest night is refused: `from_date must be on or after 2025-11-01: only the last 400
nights of sales are kept`.
Each night of the range that `recipes.sold` holds is drained with `trade_drain_run` by today's recipes, sizes and own articles (`recipes_book_tables` of `recipes.keep`) and
added with `trade_drain_add`; more than 256 stock items or products in the sum, or a sum beyond 64 bits, fails with a
text that asks for fewer nights. Answers past 24,576 shown bytes end with a "not shown" line.

| File | Pins |
|---|---|
| `tests/recipes_ask_read_test.c` | the list, its filters, offsets and the cut, `get_recipe` for products, stock items and products off the menu, the argument texts, broken calls |
| `tests/recipes_ask_sold_test.c` | the drain of a night and a range, refunds, stock without a size or category, nights without sales, nights older than the ring, the missing list, a product its own article restocks, a supplier article as a part, the night arguments, 400 nights, the 256 limit |
| `tests/recipes_ask_write_test.c` | the facts by value with their answers, decimals, limits, every refusal text, full tables, person 0 |
| `tests/recipes_ask_fuzz.c` | random books and nights and random or generated arguments: one answer, at most one valid fact only for a signed-in person, and a book that stays sorted and drainable after the facts fold |
