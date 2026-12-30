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
added with `trade_drain_add`; a night with 256 products, the most `mix.night_sold` carries, is said to miss the others; more than 256 stock items or products in the sum, or a sum beyond 64 bits, fails with a
text that asks for fewer nights. Answers past 24,576 shown bytes end with a "not shown" line.

## Data for a page

`list_recipes` and `get_recipe` also answer in page mode (`rows_looked`, `conn` bits 63 and 62 set) with
`recipes_ask_product_table`: outer shape `RECIPES_ASK_SHAPE_PRODUCT` (2), one list `parts` of shape
`RECIPES_ASK_SHAPE_PART` (3). Shapes `RECIPES_ASK_SHAPE_MISSING` (4) and `RECIPES_ASK_SHAPE_DRAINED` (5) are reserved.
Error replies keep their error flag with no data bytes; all other reads and all writes answer `"not on a page yet"`
(writes still emit their fact). The text answers stay unchanged.

Outer row `PRODUCT` (keys 1 to 8):

| Column | Kind | Label | Rank | Class | Value | Left out when |
|---|---|---|---|---|---|---|
| `id` | identity | Number | 3 | open | product number as text | never |
| `name` | words | Name | 1 | open | item name; `(no name)` when empty; `not on the menu` when missing (`get` only) | never |
| `group` | words | Category | 2 | open | first category name; `(no name)` when empty; `no category` when none or absent | item missing (`get` only) |
| `state` | state | Recipe | 1 | open | `stock_item`, `no_recipe_yet`, `uses_no_stock`, or `recipe` (in this priority order) | never |
| `state_words` | words | Recipe | 1 | open | `Stock item`, `No recipe yet`, `Uses no stock`, or `Recipe` (`words_of` = `state`, key 8) | never |
| `size` | words | Size | 2 | open | `bottle 700 ml`, `pack 24 pieces`, `pack 1 piece`, or `no size` | not a stock item |
| `used_by` | number | Used by | 3 | open | `recipes_book_users`, including 0 | not a stock item |
| `summary` | words | Recipe | 2 | open | parts joined by `, ` as amount and name, at most 200 bytes; cuts whole parts with ` ...`, or on a UTF-8 border when the first part alone does not fit | `get`, or fewer than 1 part |

Inner list `parts`, rows `PART` (`get` only, at most 8, in recipe order, including for a stock item with a recipe; keys 1 to 7):

| Column | Kind | Label | Rank | Class | Value | Left out when |
|---|---|---|---|---|---|---|
| `id` | identity | Number | 3 | open | stock number as text | never |
| `open` | link | Open | 1 | open | `product:<stock>` | no item with this number in the book |
| `amount` | words | How much | 1 | open | `40 ml`, `2.5 pieces`, `1 piece`, or just the number without a known unit | never |
| `name` | words | What | 1 | open | item name, `(no name)`, or, for a linked article without an item, its name and code (`House tonic (W-75)`) or `supplier article CODE` when the article has no name | never |
| `pack` | words | Bottle or pack | 3 | open | size words from `recipes_book_pack`, or `no size` | never |
| `amount_number` | words | Amount | 3 | open | amount in thousandths (`40`, `2.5`, `0.125`, `1`) | never |
| `unit` | words | Unit | 3 | open | `ml` or `piece` | unit unknown |

### For a page

`recipes_ask_product_collect` fills the rows of one product straight from the book, in a table of its own (`recipes_ask_page_table`).
A product that is neither on the menu nor in a recipe has no row. Every column is open.

| Place | Column | Value |
|---|---|---|
| the product | `id`, `name`, `on_menu` | its number; its name when it has one; whether it is on the menu |
| | `stock`, `recipe` | whether it is a stock item; `none`, `empty` (a recipe without parts) or `parts` |
| | `size_milli`, `unit` | what one bottle or pack holds, in thousandths of `ml` or `piece`; not known when none is written |
| | `used_by_count`, `more_users_count` | for a stock item: how many recipes use it, and how many of them are not in the rows |
| `parts` | `id`, `to_product`, `role`, `name`, `amount_milli`, `unit` | every row leads to a product. `role` `part`: it goes into this product; `user`: a drink that uses this stock item, at most 20 with those in `plain`, in book order, when the item has no parts of its own |
| `plain` | the same without the link, and `product_number`, `article_code` | the rows that lead nowhere: a part that is not in the book, or a drink off the menu |

The rows hold facts only; the sentences stand in the document of the page.

Left out on purpose (no column): `item.status`, categories 2 to 4, and `link.eik`.

State key and words pairs (in `recipes_ask_state_pairs`): `stock_item` / `Stock item`, `no_recipe_yet` / `No recipe yet`,
`uses_no_stock` / `Uses no stock`, `recipe` / `Recipe`.

Bounds on loops: `summary` builds in one pass over at most 8 parts (`RECIPES_PARTS_MAX`), tracking the last whole-part
length that fits in 196 bytes instead of rescanning for `, `. `recipes_ask_data_utf8_cut` walks backward across UTF-8
continuation bytes at most `limit` steps (196 for summary). `list` iterates at most 512 items (`RECIPES_KEEP_ITEMS`);
`lib/view/rows` stops emitting after 40 rows (`ROWS_PAGE_ROWS`) and records the rest count. For each stock item,
`recipes_book_users` and `recipes_ask_page_users` scan at most 512 recipes of at most 8 parts.

| File | Pins |
|---|---|
| `tests/recipes_ask_read_test.c` | the list, its filters, offsets and the cut, `get_recipe` for products, stock items and products off the menu, the argument texts, broken calls |
| `tests/recipes_ask_sold_test.c` | the drain of a night and a range, refunds, stock without a size or category, nights without sales, nights older than the ring, the missing list, a product its own article restocks, a supplier article as a part, the night arguments, 400 nights, the 256 limit |
| `tests/recipes_ask_write_test.c` | the facts by value with their answers, decimals, limits, every refusal text, full tables, person 0 |
| `tests/recipes_ask_fuzz.c` | random books and nights and random or generated arguments: one answer, at most one valid fact only for a signed-in person, a book that stays sorted and drainable after the facts fold, page-mode answers open cleanly with nothing unnamed or idless and no overflow, and a stock item page's note count matches its drink rows and rest row |
| `tests/recipes_ask_article_test.c` | the name and the code of a supplier article in a recipe, in the text and in the cells; the old words without a name or without the article; the longest name and code; a product of the menu keeps its own name |
| `tests/recipes_ask_page_test.c` | the rows of a page: parts, what there is of a recipe, stock-item drinks (links, units, 20-row cap and how many more, last part, missing drink, 55-byte UTF-8 and empty names, own recipe with and without parts, buffer too small for drinks), a product nobody knows, a recipe whose product or part is gone |
| `tests/recipes_ask_golden_test.c` | golden text answers for `get_recipe` and `list_recipes` written and passed before the data changes |
| `tests/recipes_ask_data_words_test.c` | `recipes_ask_data_put_amount` vs `recipes_ask_amount`, units and sizes, `summary` at 200 and 201 bytes, whole-part cut, single long UTF-8 cut, hostile continuation bytes |
| `tests/recipes_ask_data_test.c` | table shape and columns, full rows, states, stock variants, 8 parts, missing and removed parents, 0/1/40/41/512 rows, offsets, text/data id agreement, text budget vs 40-row data cap, hostile text as valid JSON, no leakage of status/extra categories/eik, errors and writes in page mode |
