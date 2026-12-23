# editorial/resolve_case

What `../posting_ask` reads off a message and its post while a person settles it. No call, no state, no words.

- `resolve_case_is_match(follow, record)`: a look found this message, and no person has said yet whether it is the post.
- `resolve_case_new_text_waits(entry, record)`: a newer text of the post is approved or planned.
- `resolve_case_is_behind(entry, record)`: the message shows a text that is not the present one, and no newer one is approved.
- `resolve_case_next_step(entry)`: what the post needs after the message is settled, as `resolve_words_next`.
- `resolve_case_no_second_send(words, mode)`: why the post cannot be sent once more, `RESOLVE_WORDS_NO_CLEAR` when it can.
- `resolve_case_unclear(pubs, post_id, is_change)`: the send (or the change) of a post whose answer was lost, else `NULL`.
