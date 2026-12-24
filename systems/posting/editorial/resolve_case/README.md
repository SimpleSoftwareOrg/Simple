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
