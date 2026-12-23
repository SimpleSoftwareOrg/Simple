# lost_words

What a person reads about a planned post that lost its approval: why, and the next step. No state, no events.

`lost_words_why` takes the reason that `posting_content` kept when the approval was lost (`earlier_why`) and the words of
`approval_words`, so a new cause there appears here by itself. A moved event is named with the start that was approved and
the start of today, also after Simple has written a new draft. When the event is back at the approved start, the start of the text that
waits is named instead. When `posting_content` no longer holds the post, or kept no
reason, the reason of `editorial.post_stale` is put into words.

`lost_words_settle` comes before every other step: while the answer to a send of this post is lost, the action is `resolve` with
the `pub_id`, and only after it the new text, the approval and the time. Otherwise its `pub_id` is `NULL`.
The same step comes first when the number of the post that is online is not known: `resolve`, then the approval.
`lost_words_put_action` writes ` action=` with the id that belongs to it.

`lost_words_next` names the next step, for the alert and for `waiting`:

| State of the post | Action | Step |
|---|---|---|
| stale (or any other) | `edit` | show, edit, approve, schedule; or withdraw |
| stale, because a setting of its channel changed | `approve` | show, approve, schedule; or withdraw |
| stale, and no rule sends its event to the channel any more | `withdraw` | withdraw; to post it all the same, compose |
| draft | `approve` | show, approve, schedule; or withdraw |
| draft, written for another start than the event has | `edit` | show, edit, approve, schedule; or withdraw |
| approved | `schedule` | schedule; or withdraw |
| approved, and its event has moved since | `withdraw` | show, withdraw, edit, approve, schedule |
