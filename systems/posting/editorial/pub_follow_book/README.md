# pub_follow_book

What Simple noted about every change and deletion of a message that is online: the actions, the marks, how they are read and changed.
A helper: it emits no events, has no clock and no writable data. `../pub_follow` keeps one `pub_follow_state` as its selector and folds
the log into it.

- `pub_follow_book.h`: the state and the questions that need nothing else. `pub_follow.h` includes it, so a reader needs no second include.
- `pub_follow_book_list.h`: the questions that also need the publications, as a plain list of records or a `publications_book`:
  the one that brought the number of a message, whether a person typed it (`pub_follow_typed_number_of`), whether a newer text of the post
  is out (`pub_follow_newer_is_out`), and whether a lost answer is still open (`pub_follow_lost_is_moot`, `pub_follow_is_unclear`).
  `pub_follow.h` includes it so callers keep the same names and signatures.
- `pub_follow_book_write.h`: a new action, a mark, the count of dropped ones, the folds of the three `pub_follow_*` events.
  Only the folds of `pub_follow` use it.

| File | Content |
|---|---|
| `src/pub_follow_book_find.c` | the action and the mark of a publication, the counts |
| `src/pub_follow_book_open.c` | what is still open: a deletion refused, lost or waiting, a change refused, what was left to a person |
| `src/pub_follow_book_fold.c` | what a new operation, an alert and a closed publication change in the kept state; `../pub_follow` calls it from its fold |
| `src/pub_follow_book_gone.c` | whether the message of a publication, or the one that a change was made for, is gone |
| `src/pub_follow_book_list.c` | the questions about a list of publications |
| `src/pub_follow_book_quick.c` | a change that landed while a newer one was on its way: which message the newer one points at |
| `src/pub_follow_book_words.c` | the word for `show` |
| `src/pub_follow_book_write.c` | a new action, a mark, a message left to a person, a deletion given up, a withdrawal noted and taken back, the count of dropped ones |

A withdrawal that a person has to finish by hand is kept with its message: `withdrawn_for` is the reason of the alert, also on a message that
was corrected before. It stands (`pub_follow_withdrawal_stands`) until a text is approved that changes this message; writing a text does not end it.
`pub_follow_withdrawn_for` gives that reason, so that `show` says "withdrawn" only when a person called `withdraw`.
Then `wanted_again` is set, and `pub_follow_wanted_since_us` gives the time, also for the corrections that follow. The next withdrawal starts anew.
`changed_since` remembers that a text was approved, or the event changed, while the withdrawal stood. `withdraw` or a cancelled event then
asks the channel once to delete the message, if the message can be deleted by now; without it the message stays with the person.

A question that needs more of the publications (the text of a number, whether a message may be changed or deleted, what `withdraw` does) is in
`../pub_follow`, because a helper reads no module. `tests/pub_follow_book_test.c` covers the lookups, the words and a full table; the rest is
tested by `../pub_follow`.

While an action is `IN_FLIGHT`, its `reason` says whether the call came back and goes again: 0 it is on its way, `PUB_FOLLOW_BACK` it was not
taken, `PUB_FOLLOW_BACK_FOR_A_PAUSE` the channel asked for a pause. `pub_follow_waits_to_leave` is true then and while the action is `PENDING`.
