# recipes.ask

The tool module of Trade's `recipes` subsystem (feature plan R-7, F521). It reads a `call.asked` with `lib/view/args` and
answers it with one `call.reply` (`lib/view/rows`); a write that holds also emits its fact first.

| Part | Content |
|---|---|
| handles | `call.asked` (`RECIPES_CALL_ASKED`, with its tail: the arguments object) |
| emits | `recipes.recipe_set`, `recipes.recipe_dropped` or `recipes.size_set` (at most 1), then `call.reply` (1) |
| reads | `recipes.book` |
| state | none; scratch `recipes_ask_scratch` (arena 262,144 and text 4,096 bytes) |
| tool index | the row of `recipes_table`: 0 `list_recipes`, 1 `get_recipe`, 2 `set_recipe`, 3 `remove_recipe`, 4 `set_stock_size` |

## Order of checks

1. A call outside `call.asked`'s ranges is dropped without an answer (the runtime refuses it before).
2. No book, no scratch, a tool of 5 or more, a tail not as long as `args_bytes` or arguments that are not a JSON object:
   `Failed: the recipes are not available.` as an error.
3. Unknown keys first (`unknown argument: <key>.`, the key cut to 64 bytes), then the arguments in the schema's order; the first
   failure is the answer, an error, with a line end.
4. The book's checks: a product on the menu, stock items in a `Stock: ` category with a size, a stock once per recipe, the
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

| File | Pins |
|---|---|
| `tests/recipes_ask_read_test.c` | the list, its filters, offsets and the cut, `get_recipe` for products, stock items and products off the menu, the argument texts, broken calls |
| `tests/recipes_ask_write_test.c` | the facts by value with their answers, decimals, limits, every refusal text, full tables, person 0 |
| `tests/recipes_ask_fuzz.c` | random books and random or generated arguments: one answer, at most one valid fact only for a signed-in person, and a book that stays sorted and drainable after the facts fold |
