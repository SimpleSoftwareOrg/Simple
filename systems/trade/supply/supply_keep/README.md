# supply.keep

The fold module of `trade.supply` (F524). It keeps the selector `supply.book` (368,928 bytes): at most 4 suppliers, 512 articles
each, and for each article its last 8 prices, newest first, with the counters `observed`, `unmatched` and `refused`.

| Fold | Effect |
|---|---|
| `supply.supplier_set` | adds the supplier by its EIK, or renames it; a fifth supplier or an empty EIK counts as refused |
| `supply.article_set` | adds or changes the article by its code under a known supplier; a unit other than ml or piece, a pack outside 1..100,000,000, an empty code, a 513th article or an unknown supplier counts as refused |
| `supply.prices_set` | each row whose code is an article of the supplier becomes a price on `effective` (source 1); other rows count as unmatched; a broken list counts as refused |
| `trade.foreign` `invoices.lines_set` | each line of a known supplier's invoice whose code is one of its articles becomes a price of source 2 on the issue day; lines of an unknown supplier are skipped |

A price on the same day from the same source replaces the kept one. A ninth price drops the oldest; a price older than the
eight kept is dropped.

Invoice lines become pack prices by their unit: `pack` as is; `piece` as is for an ml article (one bottle is one pack) and times
`pack_milli` / 1,000 for a piece article; `litre` times `pack_milli` / 1,000,000 for an ml article. Rounding is half up. A
`kilogram` line, a piece or litre line the article cannot take, a line with no code, a quantity or price of 0 or below (refunds
and discounts) and a price above 1,000,000 EUR count as unmatched.

Accessors: `supply_book_supplier` (by EIK), `supply_book_article` (by code), `supply_book_price_on` (the newest price effective
on or before a day; the latest price is the one on day 47,481).

Tests: `supply_keep_test` (by value, through the kit `tests/supply_keep_kit.c`), `supply_keep_fuzz` (random folds; the history
stays sorted and the price on a day is never later than the day).
