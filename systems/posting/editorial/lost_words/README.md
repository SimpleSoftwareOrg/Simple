# lost_words

What a person reads about a planned post that lost its approval: why, and the next step. No state, no events.

`lost_words_why` takes the reason that `posting_content` kept when the approval was lost (`earlier_why`) and the words of
`approval_words`, so a new cause there appears here by itself. A moved event is named with the start that was approved and
the start of today, also after Simple has written a new draft. When `posting_content` no longer holds the post, or kept no
reason, the reason of `editorial.post_stale` is put into words.

| State of the post | Action | Step |
|---|---|---|
| stale (or any other) | `edit` | show, edit, approve, schedule; or withdraw |
| draft | `approve` | show, approve, schedule; or withdraw |
| approved | `schedule` | schedule; or withdraw |
