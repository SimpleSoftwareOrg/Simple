# need_words

What a post needs from a person: one answer for `waiting`, `show`, `where`, `waiting_all` and `alerts`. Values only: no state, no
events, and no module is read, so the caller fills `need_words_post` (state, pictures, the channel's least number, the message, whether the text says nothing).

| Need | When | Action | Step |
|---|---|---|---|
| picture | a draft with fewer pictures than its channel needs | `show` | put the picture into the event's page in the calendar |
| picture by edit | the same, but the post has no event | `edit` | add a picture with `edit` |
| picture refused | the channel cannot take the picture's address; the caller hands over the sentence | `show` | call `show`: `../approval_words` names the step for each cause |
| text | a draft whose text says nothing, unless it goes out bare (below) | `edit` | write its text with `edit`, then approve |
| approval | any other draft | `approve` | look at it, then approve or reject |
| new look | the post is stale | `edit` | edit, then approve the new revision |
| gone | a later look did not find the message | `show` | open the channel and look first; withdraw only if it is really gone |
| rejected | the channel rejected the message after it had taken it, at first or after an edit; it does not say whether an older version is online | `show` | open the channel and look; then withdraw, edit, approve, schedule |
| gone or rejected, the event has begun | the same two, `has_begun` set | `show` | open the channel and look; then only withdraw: nothing is sent a second time after the start |

The missing picture comes before the missing text, and both before the approval, because `approve` refuses such a draft. A post goes
out bare when its channel sends the event as its own fields and its route's form names no parts (`../../shared/posting_content`). A draft that
changes the text of a live post needs no picture: `../posting_facts` then leaves the pictures out, as `approve` does. `need_words_pack` is the step for a pack that a person posts by hand, before and
after the start of its event, and `need_words_put_drafts` is the one line of `alerts` for all waiting drafts of a channel. `need_words_refuse_pictures` is
the answer to an approval or a plan that lacks pictures. `need_words_pictures_missing` says whether a post has fewer pictures than its
channel needs.
