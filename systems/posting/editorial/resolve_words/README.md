# resolve_words

Pure helper: what a person reads about a publication whose answer from the channel was lost. It holds no state and depends on no
module; the caller fills `resolve_words_case`. `posting_ask` uses it for `resolve`, `edit` and `withdraw`, `approval_words` for
`approve` and `schedule`.

| Function | Writes |
|---|---|
| `resolve_words_look` | How to check: the channel, the beginning of the text, the time near which to look, and the start that was SENT (`event`, see `sent_words`) |
| `resolve_words_ask` | What is not known, how to check, and the answers that fit this case |
| `resolve_words_ask_number` | That the post is online and its number is not known, and the two ways on: the number, or deleted by hand |
| `resolve_words_match_first` | Why `schedule` refuses while a found message is not settled, and that `resolve` comes first |
| `resolve_words_ask_match` | The same for a message that a look found: whether it is this post, and the answers that fit |
| `resolve_words_no_match` | That Simple leaves such a message alone from now on, and how to post it after all, unless the event has begun (`is_begun`) |
| `resolve_words_online` | The noted number and what Simple can do with the message, or why it can do nothing with it |
| `resolve_words_again` | When the post goes out once more, and what to do if the first message appears after all |
| `resolve_words_left` | That the publication is closed, and how to post it later; after the start of the event (`is_begun`) that nothing is left to do; for a change, that only the change did not arrive |
| `resolve_words_stays` | Why a message that was to be deleted is still there (`resolve_words_stay`), and the one call after deleting it by hand: `withdraw`, or `resolve` when a new text stands beside it |
| `resolve_words_deleted` | That the old message counts as gone on the person's word, while the new text is approved and not online yet |
| `resolve_words_two_online`, `resolve_words_old_gone` | That an old and a new post are online and the step, and the answer after it |
| `resolve_words_gone` | That the post counts as not online on the person's word, that Simple has not looked, and the step (`next`) that puts the waiting text online |
| `resolve_words_blocked`, `resolve_words_settle` | Why another action has to wait, with the `pub_id` for `resolve` |
| `resolve_words_change_lost`, `resolve_words_deletion_lost` | Why a new text has to wait for a lost change or a lost deletion |
| `resolve_words_put_deletion` | The answer of a `withdraw`: a deletion still runs, is asked once more, is not asked because the destination changed, the channel cannot delete, the number is not known or a person typed it, or a message was only closed on the word of the person |
| `resolve_words_typed_number_edit` | The answer of an `edit` of such a live post: the way to a corrected one |
| `resolve_words_typed_number_begun` | The same after the start of the event: by hand only, no new post |
| `resolve_words_text`, `resolve_words_text_step` | A text written by hand whose event changed: the question, the answer "it still fits", why it is not taken (old address, newer text), and the step in the alert |
| `resolve_words_close_first`, `resolve_words_give_up` | What is left when the post cannot be sent again |
| `resolve_words_refuse` | One sentence for each `RESOLVE_WORDS_NO_*` |
| `resolve_words_taken` | The refusal of a number that belongs to another post, with the title, the start and the id of that post |
| `resolve_words_typed_number_left` | The answer of an `edit` of a withdrawn post whose message with a typed number is still online |

With `is_refused` the case is a change the channel refused: `ask` and `online` then speak of a correction by hand, and `ask` names the title and
the start the event has NOW. `is_typed` says that no channel was
asked, because a person typed the number of the message;
`ask` then says first to look whether that message is this post.

`RESOLVE_WORDS_LOOKS_S` is how long Simple looks for a post by itself; a test in `../../system/tests` compares it with the pauses of `chan_sync`.

At most `RESOLVE_WORDS_TEXT_MAX` bytes of the post's text are shown, cut between characters, with control bytes as spaces.

`tests/resolve_words_test.c` pins every sentence.
