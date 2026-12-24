# change_held

Pure helper: why a wanted deletion or correction does not leave now, although Simple would make the call. It reads what the alerts know
about the channel (its switch, a stop, a pause) and what `pub_follow` knows about the change. Callers: `posting_ask` (`withdraw`,
`resolve`) and `posting_facts` (`waiting`, `alerts`).

| Function | Purpose |
|---|---|
| `change_held_by_channel` | Stopped, switched off, or asked for a pause that is not over; in this order. |
| `change_held_of` | The same for one change, only while its call still waits to leave (`pub_follow_waits_to_leave`). A call on its way is not held, however the channel is switched. A call that a "too many calls" answer sent back counts as paused until it leaves again. |
| `change_held_words` | The cause in words. |

It holds no state, and without alerts nothing is held.
