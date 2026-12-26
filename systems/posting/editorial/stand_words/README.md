# stand_words

The sentences for rows of `../post_step` that no other package has words for. No state, no events, values only.

`stand_words_of` takes the twelve facts of a post and gives the action and the sentence, or nothing: then the caller keeps the words it has.
`stand_words_why` says in half a sentence why Simple does not do it by itself; a row whose alert already gives the reason has none.

| Row of `post_step` | Step |
|---|---|
| `ASK_AGAIN` | `withdraw`: the channel is asked once more to delete the old message |
| `CHANGE_REFUSED` | `resolve` with outcome online, after a correction by hand |
| `PLACE_MOVED`, `CANNOT_CHANGE`, for a draft | `reject`; an approved text has words here only when the event is hidden or marked as completed, else in `../held_words` |
| `PLACE_MOVED_STAYS`, `STAYS` | nothing has to be done; what helps if the text online is wrong. The notice stays until the event is over. Without words for `PLACE_MOVED_STAYS` when the event is hidden: that notice does not end |
| `EVENT_HIDDEN` | publish the event first; only for a post that is online, else the caller has the words |
| `APPROVE_CHANGE` | `approve`: it replaces the old text there. A message whose number was typed by hand is corrected by the person, then `resolve` |

`stand_words_of_week` has the words for `week_changed`, whatever text the post has now: only when Simple cannot change the text that is online;
else the alert keeps its own words (edit, then approve).

No sentence here sends a person to delete a message that is wanted. `tests/stand_words_test.c` holds that for every row.
