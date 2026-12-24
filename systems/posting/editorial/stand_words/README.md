# stand_words

The sentences for rows of `../post_step` that no other package has words for. No state, no events, values only.

`stand_words_of` takes the twelve facts of a post and gives the action and the sentence, or nothing: then the caller keeps the words it has.
`stand_words_why` says in half a sentence why Simple does not do it by itself; a row whose alert already gives the reason has none.

| Row of `post_step` | Step |
|---|---|
| `ASK_AGAIN` | `withdraw`: the channel is asked once more to delete the old message |
| `CHANGE_REFUSED` | `resolve` with outcome online, after a correction by hand |
| `PLACE_MOVED`, `CANNOT_CHANGE`, for a draft | `reject`; for an approved text the words are in `../held_words` |
| `PLACE_MOVED_STAYS`, `STAYS` | nothing has to be done; what helps if the text online is wrong. The notice stays until the event is over |
| `EVENT_HIDDEN` | publish the event first |
| `APPROVE_CHANGE` | `approve`: it replaces the old text there. A message whose number was typed by hand is corrected by the person, then `resolve` |

No sentence here sends a person to delete a message that is wanted. `tests/stand_words_test.c` holds that for every row.
