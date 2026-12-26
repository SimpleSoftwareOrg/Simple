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

`lost_words_next` names the next step, for the alerts, for `waiting` and for `show`. `../post_moves` chooses it; here it gets its words:

| Step | Action | Words |
|---|---|---|
| edit | `edit` | show, edit, approve, schedule; or withdraw |
| approve | `approve` | show, approve, schedule; or withdraw |
| approve, and the place of the post went away | `route_ids_set` | set the destination again, then show, approve, schedule; or withdraw |
| schedule | `schedule` | schedule; or withdraw |
| write again | `withdraw` | show, withdraw, edit, approve, schedule |
| compose | `withdraw` | withdraw; to post it all the same, compose |
| publish the event | `show` | publish the event in the calendar first, then show again; or withdraw |
| withdraw | `withdraw` | nothing can go out for this event any more |
| reject | `reject` | the new text can not go out any more; the post that is online stays |
| replace | `withdraw` | the channel cannot change the post that is online: if its text is wrong, withdraw (and do what an alert then says about the old message), then edit, approve, schedule; a draft may also be rejected |
| leave | `show` | the new text can not go out any more; the post that is online stays |

The destination comes before the approval, because the address of the button is set with it: an approval given before it does not cover the button.

After an older message came online (`POSTING_APPROVAL_OLD_CAME`), `approve` says that the approval is for that message, without `schedule`; `show` says what happens to it.

While a post is online, the words of every step say that `withdraw` takes back that post, and a draft is closed with `reject`.
