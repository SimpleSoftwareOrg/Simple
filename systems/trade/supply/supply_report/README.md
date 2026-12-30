# supply.report

The tool module of Trade's `supply` subsystem that answers the three report tools (feature plan R-7 and R-8, F525):
`get_restock_cost` (`SUPPLY_TOOL_RESTOCK`), `get_contribution` (`SUPPLY_TOOL_CONTRIBUTION`) and `get_restock_order`
(`SUPPLY_TOOL_ORDER`). `supply.ask` answers the other six and is silent on these. It keeps no state and emits only its replies.

It reads three selectors of its own subsystem: `supply.book` (suppliers, articles and prices, `supply.keep`),
`supply.staff` (the staff pay of each night) and `supply.nights` (what each night drained, its gross sales and entries, as
`recipes.drained` last sent it). It reads nothing of another subsystem (evwire finding 18): the drain is computed in
`recipes` and sent over as `recipes.night_drained`.

## The tools

A call names one night (`date`) or a span (`from_date`, `to_date`, at most 62 nights; the old `from`, `to` are still read); `get_restock_order` needs the span and a
supplier.

| Tool | Answer |
|---|---|
| `get_restock_cost` | per night, per stock item: the drained amount, the article it is bought as (the first article of a supplier with that stock item and a unit that fits), its net pack price effective on or before the night, the cost net and with VAT; the night's total and the span's total |
| `get_contribution` | per night: net income (gross ÷ 1.20, D9), staff pay, restock cost (net) and what remains, also per visitor (the night's entries); the span's totals; a night with sales and no shift in a non-full staff book says the staff cost is not known (no shift with a person) and marks the contribution and visitor figure as before staff cost (in a span total with known staff nights too, it says staff cost missing for N night(s), and keeps any `not all costs are known` and `staff cost may not be complete` notes in the same bracket); a night with shifts says how many have no pay in this book and when the staff book had no room for an event or a shift of it, so its staff pay may not be complete and the contribution may be too high |
| `get_restock_order` | per article of the supplier: the drained amount over the span in whole packs rounded up, and the cost at its latest net pack price |

A product without a recipe that an article in pieces names drains itself (F526), so it is a stock item here like any other: 30 bottles
sold of a case of 24 cost 30/24 of the case, and the order asks for 2 cases.

A stock item is named by the first supplier article that restocks it ("stock 201 | House gin 0.7"). A stock item no
supplier article restocks shows its id and a hint to add one with `set_article` (its name and price come from that
article). One without an article, without a price or whose cost would overflow is listed as not costed and counted. When the price of the night left the kept ones, the item is not costed either: another
article does not stand in for it. The total of `get_contribution` says for how many nights the restock cost is not complete.
Beside such a cost the contribution, of the night and of the span, says that it may be too high. A night `supply.nights` does
not hold shows as without sales; a night older than the 256 it keeps, when it is full, shows as not available and is left
out of the totals; a night sent with its lines incomplete (`RECIPES_DRAINED_PARTIAL` or `SUPPLY_NIGHT_CAPPED`) is noted.
The drained amounts are the recipes' as they were when the night was last sent (see `recipes/recipes_drained`).

| File | Pins |
|---|---|
| `tests/supply_report_restock_test.c` | one night costed at its prices; each night at the price effective on it; a night without sales; items without an article or too large; an article of another unit; older and incomplete nights noted; the span checked; other tools and broken calls |
| `tests/supply_report_contribution_test.c` | a night's net income less staff and restock; a night or span with sales and no shift with a person (staff not known, before staff cost or staff cost missing for N night(s) on mixed spans, visitor figure matches); unknown staff with uncosted goods and/or no-pay shifts in the same bracket; 62-night max-note answer fits its room; staff without room in the book; shifts with no pay (not a real 0) counted and marked without adding -1; a span and its totals; removed events and uncosted items; an empty night and span; a night older than the kept nights |
| `tests/supply_report_order_test.c` | whole packs covering the drained amount; an unpriced article; only the first article of a stock item ordered; a supplier with nothing drained; the largest order when all its prices left; the supplier and span checked |
| `tests/supply_report_fuzz.c` | random books, nights and calls: every call gets one reply with text, and the same call answers the same |

The kit `tests/supply_report_bench.c` stages the three selectors and runs a call.

## Goods of a night or a month

`supply_report_goods.h`: `supply_goods_night` and `supply_goods_span` (1 to 62 nights, else false), for a page. Pure, the
caller owns the scratch; the lines are priced as the tools price them, so `net_cents` is the total of `get_restock_cost`.
The night masks have the first night at bit 0. `uncosted_lines` counts night lines, the `_items` fields different stock
items. `known` is 0 when the sum overflows or over 256 items are uncosted: money and counts are 0, the masks hold.
A product sold without a recipe and without an article is missing in silence here; it can be counted from `recipes.sold`
and `recipes.book` (`unrecipied_count`). Pinned by `tests/supply_report_goods_*`.

