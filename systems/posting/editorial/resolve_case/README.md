# resolve_case

Pure helper: the decisions of `resolve` that need only one publication and its post, moved out of `posting_ask` to keep that module
inside its size limit. It holds no state, makes no call and depends on no module.

| Function | Answer |
|---|---|
| `resolve_case_next_step` | What the text of the post needs next: an approval, an edit, or nothing. |
| `resolve_case_no_second_send` | Why this publication may not be sent once more, or `RESOLVE_WORDS_NO_CLEAR`. |
| `resolve_case_channel` | The service of the channel; also notes whether it can edit and delete. |
| `resolve_case_due_again`, `resolve_case_left` | The event for a second send, and for giving the publication up. |
| `resolve_case_online` | The event for a message that a person found online. |
| `resolve_case_delete_again` | The event that asks once more for a deletion. |
| `resolve_case_to_a_person`, `resolve_case_closed` | The events that leave a message to a person, and that close it on a person's word. |
| `resolve_case_note_post` | What the words need from the post: its next step, whether its event has begun, whether its text is newer or withdrawn, and whether the destination still stands. |
| `resolve_case_is_held`, `resolve_case_note_held`, `resolve_case_put_held` | Whether the deletion of a message waits because its channel holds it (`../change_held`), and what the words say of it. |
| `resolve_case_init_words`, `resolve_case_is_changed`, `resolve_case_time_over`, `resolve_case_read_number` | Pure setup for `resolve_words_case`, refused-edit change check, late/after-start answer check, and message number parsing. |
