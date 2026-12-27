# editorial.posting_order

The order of the rows a person reads in `waiting`, `alerts` and `where`. Values only: no state, no events.

| Function | What it does |
| --- | --- |
| `posting_order_rank` | the place of an event: not over yet, nearest first; then without a date; then over, latest first |
| `posting_order_compare` | rank, then stamp, then kind, then id |
| `posting_order_consider` | keeps the smallest key behind the cursor, so a list is walked without sorting it |
| `posting_order_page_init` | prepares a caller-owned buffer for up to `POSTING_ORDER_PAGE_MAX` (41) keys behind a cursor |
| `posting_order_page_offer` | keeps the smallest N distinct keys strictly behind the cursor in `posting_order_before` order |

A key with the rank `POSTING_ORDER_HIDDEN` is never chosen. A key equal to the cursor is not behind it.
When two offered keys compare equal under `posting_order_before`, the first seen is kept.
The only loop in `posting_order_page_offer` is a binary search bounded by `POSTING_ORDER_PAGE_MAX` (at most 6 steps).
