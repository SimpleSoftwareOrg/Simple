# held_words

Pure helper: the one row about an approved text that is held back, or about a stale text beside an older post. No state, no clock.

`held_words_read` collects the facts, `held_words_row_of` picks one row of the table, `held_words_step_of` gives its reason, its call and
its words. `alerts`, `waiting`, `show`, `approve` and `schedule` all ask here, so they name the same call.

| What is so | The call it names |
|---|---|
| an older post is online that Simple cannot change | `reject` gives up the new text; the old post stays |
| a person posted the older post by hand | `reject`; the new text is not sent |
| the sender refused the change of an older post | `edit` |
| an older post may be online, nobody knows | `resolve`, or nothing while Simple still looks |
| the older post must go and does not | the deletion comes first; the row names it |
| nothing is online any more | `schedule`, or `approve` after a change of the event |
| the event has begun | nothing goes out any more |
| the text is stale and the older post cannot be changed | nothing has to be done; a wrong text is corrected by hand, or `withdraw` takes it down |

A row never promises a call that the command would refuse. `held_words_test` runs over every combination of the facts and checks that.
