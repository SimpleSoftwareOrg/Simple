# live_words

The step that helps when the event of a live post changed. No state, no events, values only.

| Event | Channel | Action | Step |
|---|---|---|---|
| changed | can edit | `show` | by the state of the post: approve the new version, choose between the kept text of a person and the new one (`is_kept`), write a new text, or nothing; "replaces the old text by itself" only while a change is on its way, never after one that did not arrive (`is_ended`) |
| changed | cannot edit | `show` | says so; take the post down, then edit, approve and schedule it as a new one |
| unchanged, the channel refused the new text | any | `withdraw` | take the post down, then edit, approve and schedule it as a new one |
| the same, or an old post stayed online, and the event has begun | any | `show` | nothing goes out any more and the old text may be right: correct it by hand if it is wrong |
| removed, cancelled, hidden | any | `withdraw` | only if the post should not stay online |

While that refused text is the approved one, `../posting_facts` names `resolve` instead: correct it by hand, or take it down.

`live_words_left` and `live_words_left_do` are for an old post that is online after a person had said it is not: the reason, for one or
for two posts, and the step while the new text has not gone out. After the start, on a channel that cannot change the post, that step names no
new post: correct it by hand, or take it down; else the row ends with the event.

`live_words_found` and `live_words_found_do` are for a possible match, a message that a look found: its number, the beginning of the text,
that Simple does not know whether it is its own post, and the step for each answer (it is this post, it is not, it shall not stay).

While the approved text of such a post waits for the other posts of its week, the step says so; `is_soon` says that nothing holds it: then the next tick
makes the alert that names the step.

"By hand" appears only where the channel cannot delete a post either, or where a person typed the number of the message or a look found it (`is_typed`):
Simple never changes or deletes such a message, and `live_words_typed_change` says so when its new text was approved.
`live_words_typed_step` puts `posting_view_put_look_first` (`../posting_lines`) before such a step: a mistyped number may name another
message, which must be neither overwritten nor deleted. `tests/by_hand_words_test.c` goes through every sentence of this module,
`../resolve_words` and `../approval_words`, and fails when a step "by hand" comes without that look.
