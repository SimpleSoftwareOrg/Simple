# failed_words

What a person reads about a planned post that was refused for good: why, and the next step. No state, no events, values only.

`failed_words_why` repeats the words that were stored with the refusal. Without them it says who refused: the platform with its
HTTP status, a desk run that ended without posting, a person's report, or that no reason was given.

When Simple itself held the post back, `held_why` says what today's rules see in the way (`posting_content_held_why`), not a recorded cause. So the
sentence for an older message that may still be online claims no cause. Every other value, also one that this build does not know, reads as
"the reason is not known".

| State of the post | Action | Step |
|---|---|---|
| scheduled (the usual one) | `withdraw` | show, withdraw, edit, approve, schedule; or only withdraw |
| scheduled, and no rule sends this event to this channel any more | `withdraw` | withdraw; to post it all the same, compose |
| any other | as `../lost_words` | as `../lost_words` |

While the answer to a send of the post is lost, the step is `resolve`, as in `../lost_words`.

The first step is `withdraw` because `edit` refuses a planned post, and a new time alone does not send the same revision again.

`failed_words_way_of` is for the pages, which have a sentence of their own for the two ways that send the post again. An old message that is still online is
seen in the facts, whatever the row tells: an alert has its own words for it. The usual way is named only when the row (`told`) says that very step. Every
other step is `FAILED_WORDS_OTHER_WAY`, and the page keeps its words.
