# live_words

The step that helps when the event of a live post changed. No state, no events, values only.

| Event | Channel | Action | Step |
|---|---|---|---|
| changed | can edit | `show` | by the state of the post: approve the new version, edit and approve, or nothing |
| changed | cannot edit | `show` | says so; take the post down, then edit, approve and schedule it as a new one |
| removed, cancelled, hidden | any | `withdraw` | only if the post should not stay online |

"By hand" appears only where the channel cannot delete a post either.
