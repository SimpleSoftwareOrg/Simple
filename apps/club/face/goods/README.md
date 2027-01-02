# What the goods of a month cost, for the Money page

`face_goods_month` asks `supply_goods_span` for the first of the month to the last night that is over or running and hands
`money.costs_month` plain numbers. A month not begun, a missing state, a sum past its bounds, more than 1,024 different
products, or a month in which nothing sold is covered give `known` false and no amount.

| Figure | Rule |
|---|---|
| `units_sold` | how many products `recipes.sold` holds for the span, drinks and food alike, without tickets and products with an empty recipe, rounded up |
| `units_covered` | those of them sold on a night `supply.nights` holds whole, where every stock item of the recipe (or the product itself, when an article names it) has a line that could be priced; rounded down |
| `items_without_price` | `uncosted_items`: each stock item once, whatever the reason |
| `products_without_recipe` | different products sold with neither a recipe nor an article naming them |
| `nights_without` | nights with sales that supply does not hold whole, whose income was entered by hand, or whose till sold something it could not name (without the menu, or without a record of what was sold, nobody can tell). A night not held that sold only tickets is left out, and an only-the-till day with no event whose sales are totals or have no products is left out |

A product with one part that has no price is not covered, while its other parts are in the sum: the page then says that the amount can
become more. Waste, and what is given away outside the till, is stored nowhere: the page says so beside every amount. How much a night entered by hand sold is stored nowhere either: it is in neither count and only in `nights_without`. A ticket is
what `mix_attend_mark_entries` marks. The night is the venue's night: a sale after midnight belongs to the evening before, also at the end of a month.
