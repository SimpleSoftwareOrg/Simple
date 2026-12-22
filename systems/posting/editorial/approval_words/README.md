# approval_words

Pure helper: what a person reads about an approval. The caller hands in the post's own values (`approval_words_post`), so it
depends on no module. `posting_ask` (approve, schedule) and `posting_view` (show, alerts) use the
same functions, and the facts come from `posting_content_approval_of`, the check the channels use before a call.

| Function | Purpose |
|---|---|
| `approval_words_check` | May this draft be approved with this hash? The event must hold and the post must be whole with its pictures, or an older revision must be live (then it is an edit). |
| `approval_words_may_plan` | May this approved post be planned? An edit that is already on its way counts as planned. |
| `approval_words_send_why` | Why this post cannot go out: the cause of the approval, and after it the cause of the pictures. |
| `approval_words_refuse` | Writes lead, cause and what to do. Returns false and writes nothing when the approval holds. |
| `approval_words_show` | The lines `content_hash:`, `button:` and, if there is one, the cause, for `show`. |
| `approval_words_moved_button` | ` button_address=changed from <old> to <new>` for an alert row. |
| `approval_words_start` | The event's present start, for a new revision made by a person. |

Every cause of `posting_approval_why` has its own sentence; one more says that the server no longer holds the post among its
newest 128. A moved event names both times, a changed button both addresses. The longest sentence is under
`APPROVAL_WORDS_MAX` (640) bytes. Examples:

- `Not planned: the event was moved from Friday, 15 January 2027 at 12:00 to Friday, 15 January 2027 at 13:00 after this post was
  written. To post it after all, call edit, then approve, then schedule.`
- `Not planned: the event was cancelled. Nothing goes out for it. If a post is still live, call withdraw to take it down.`

`tests/approval_words_fuzz.c` feeds any facts: the text never overflows its buffer.
