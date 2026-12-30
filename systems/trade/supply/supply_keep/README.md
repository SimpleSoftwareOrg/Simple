# supply.keep

The fold module of `trade.supply` (F524). It keeps the selector `supply.book` (3,326,240 bytes): at most 4 suppliers, 512 articles
each, and for each article its newest 128 prices, newest first, with the counters `observed`, `unmatched` and `refused`.

| Fold | Effect |
|---|---|
| `supply.supplier_set` | adds the supplier by its EIK, or renames it; a fifth supplier or an empty EIK counts as refused |
| `supply.article_set` | adds or changes the article by its code under a known supplier; a unit other than ml or piece, a pack outside 1..100,000,000, an empty code, a 513th article or an unknown supplier counts as refused |
| `supply.prices_set` | each row whose code is an article of the supplier becomes a price on `effective` (source 1); other rows count as unmatched; a broken list counts as refused |
| `trade.foreign` `invoices.lines_set` | each line of a known supplier's invoice whose code is one of its articles becomes a price of source 2 on the issue day; lines of an unknown supplier are skipped |

A price on the same day from the same source replaces the kept one. The 129th price drops the oldest one, and a price older than
the 128 kept is dropped; both count in the article's `prices_left`, and `left_from` keeps the earliest day of all that were dropped.
A corrected price whose day was already dropped counts once more, so `prices_left` is the most that can be missing, and `get_prices` says
"up to". 128 is more than two years of weekly deliveries. `supply.nights`
holds 256 nights, so with two nights a week or more no held night is older than the kept prices. A price equal to its neighbour keeps
its own place: without it, a price that comes late or is corrected would change the days after it too.

Invoice lines become pack prices by their unit: `pack` as is; `piece` as is for an ml article (one bottle is one pack) and times
`pack_milli` / 1,000 for a piece article; `litre` times `pack_milli` / 1,000,000 for an ml article. Rounding is half up. A
`kilogram` line, a piece or litre line the article cannot take, a line with no code, a quantity or price of 0 or below (refunds
and discounts) and a price above 1,000,000 EUR count as unmatched.

Accessors: `supply_book_supplier` (by EIK), `supply_book_article` (by code), `supply_book_price_on` (the newest price effective
on or before a day; the latest price is the one on day 47,481),
`supply_book_price_left` (a price was in force on the day, and it is no longer kept: the cost of that day is not known). Before
`left_from` no price ever was, so there the answer is no, and another article may stand in.

Tests: `supply_keep_test` (by value, through the kit `tests/supply_keep_kit.c`), `supply_keep_fuzz` (random folds; the history
stays sorted, the price on a day is never later than the day, and only a full article has prices that left),
`supply_keep_left_test` (random histories against a list of all prices: every day has the right price or is said to have lost it),
`supply_keep_same_test` (an article with at most 8 prices folds to the bytes it had when 8 were kept).
