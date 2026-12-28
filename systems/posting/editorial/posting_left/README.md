# posting_left

Pure helper: what the page of the waiting list knows of every post before it writes a row. It holds no state; the caller gives
`POSTING_LEFT_WORK_BYTES` (18,432) bytes, and the index is good as long as they and the viewer's books are not changed.

| Function | Purpose |
|---|---|
| `posting_left_init` | Builds the index: one pass over `POSTING_CONTENT_POSTS_CAP` (2,048), one over `POSTING_CONTENT_PUBS_CAP` (4,096) and one more over the posts. `count` is the number of posts that were taken back and are still online. For a post that was not taken back the message of its publication is asked only when the publication's out is leaving; on the ordinary online out the message cannot say `NOT_SURE`, so `posting_sheets_state_of_pub` and its search over all content posts are not called. |
| `posting_left_word` | The word that `posting_sheets` will write on a row. A sending or a deletion in doubt, or one under way, comes from the book and not from the group, so a draft can read "Not sure". |
| `posting_left_skip` | Whether the post is one of those that were taken back and are still online. |
| `posting_left_key` | The row of such a post, with its place in the order. |

A look-up probes at most 4,096 slots. `posting_left_match_test` holds the word against `posting_sheets_note_state` over every state of
one message and of two.
