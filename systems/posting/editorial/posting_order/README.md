# editorial.posting_order

The order of the rows a person reads in `waiting`, `alerts` and `where`. Values only: no state, no events.

| Function | What it does |
| --- | --- |
| `posting_order_rank` | the place of an event: not over yet, nearest first; then without a date; then over, latest first |
| `posting_order_compare` | rank, then stamp, then kind, then id |
| `posting_order_consider` | keeps the smallest key behind the cursor, so a list is walked without sorting it |

A key with the rank `POSTING_ORDER_HIDDEN` is never chosen.
