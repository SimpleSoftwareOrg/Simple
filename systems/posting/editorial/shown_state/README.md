# editorial.shown_state

Which state of a post the pages show, and why it does not go out. Values only: no state, no events, nothing sent. `posting_sheets` writes what this package
decides; the facts come from the caller (`shown_state_facts`).

| Function | Answer |
| --- | --- |
| `shown_state_note` | sets the state the page shows on an item of `posting_columns`, when the book of the publications says more than the column |
| `shown_state_put_reason` | the reason of a post that is held back or was not sent, as the row of `waiting` gives it (`held_words_row`) |
| `shown_state_note_place` | the same for one place of a post |
| `shown_state_way_out` | why the post does not go out as things stand (`goes_out_why`) |
| `shown_state_of_call`, `shown_state_of_message`, `shown_state_left` | the state of a call that is out, of a message, and of what a post left online |
| `shown_state_doubt_of` | what is not known when the state is "not sure" |
| `shown_state_is_change`, `shown_state_is_taken_back`, `shown_state_unwanted_online`, `shown_state_old_is_online` | facts the words depend on |
