# supply.goods

Pure functions for the cost of the goods the drinks sold used, by recipe, net of VAT. No event, clock, state or words.
It reads `supply.book` and `supply.nights`; `supply.report` prices its lines with `supply_goods_price`, so there is one rule.

`supply_goods_night` answers one night, `supply_goods_span` 1 to 62 nights (else false). The caller owns the scratch.

| Field | Meaning |
|---|---|
| `net_cents` | the priced lines; over one span it is the total of `get_restock_cost` |
| `held_nights`, `incomplete_nights`, `older_nights` | bit masks, the first night is bit 0 |
| `uncosted_items`, `no_article_items`, `no_price_items`, `too_large_items` | different stock items; one item can have two reasons |
| `uncosted_lines` | night lines not costed |
| `known` | 0 when the sum overflows or over 256 items are uncosted; the money and counts are then 0, the masks hold |

A product sold without a recipe or an article of its own is not in the nights at all, so it is not counted here.
