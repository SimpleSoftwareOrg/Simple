# failed_words

What a person reads about a planned post that was refused for good: why, and the next step. No state, no events, values only.

`failed_words_why` repeats the words that were stored with the refusal. Without them it says who refused: the platform with its
HTTP status, a desk run that ended without posting, a person's report, or that no reason was given.

| State of the post | Action | Step |
|---|---|---|
| scheduled (the usual one) | `withdraw` | show, withdraw, edit, approve, schedule; or only withdraw |
| scheduled, and no rule sends this event to this channel any more | `withdraw` | withdraw; to post it all the same, compose |
| any other | as `../lost_words` | as `../lost_words` |

While the answer to a send of the post is lost, the step is `resolve`, as in `../lost_words`.

The first step is `withdraw` because `edit` refuses a planned post, and a new time alone does not send the same revision again.
