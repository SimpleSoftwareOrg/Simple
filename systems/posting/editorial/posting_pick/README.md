# posting_pick

Pure helper: which rows of the waiting list come next, in the order of `../posting_order`. It holds no state, reads no clock and
decides nothing about a row: the caller gives the ranks of all posts and messages, and what is hidden has the rank
`POSTING_ORDER_HIDDEN`.

| Function | What it does |
|---|---|
| `posting_pick_batch` | how many keys the next pass can bring, at most `POSTING_ORDER_PAGE_MAX` (41) |
| `posting_pick_fill` | the next keys behind a cursor, in `pages->keys` |
| `posting_pick_skip` | moves the cursor behind the first `offset` rows; false when there are not so many |
| `posting_pick_select` | one page behind the row `after`; the first page when that row is not known or is the last one |

A post that the weekly batch holds stands in the list under the id of its message, all others under their own.
Every pass looks at `POSTS_CAP + PUBLICATIONS_CAP` (6,144) places, and at 2,048 more when a post that was taken back is still
online (`../posting_left`); `looked_at` counts them. `posting_pick_select` needs one pass, two behind a known row.
