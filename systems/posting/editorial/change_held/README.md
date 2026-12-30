# change_held

Pure helper: why a wanted deletion, correction or post does not leave now, although Simple would make the call. It reads whether the channel
is enabled (the channel table of `publications`), what the alerts know about it (its switch, a stop, a pause) and what `pub_follow` knows about the change. Callers: `posting_ask` (`withdraw`,
`resolve`) and `posting_facts` (`waiting`, `alerts`).

| Function | Purpose |
|---|---|
| `change_held_by_channel` | Disabled, stopped, switched off, or asked for a pause that is not over; in this order. A disabled channel comes first: while it is disabled, the switch starts nothing. A channel that was never set up is not judged. |
| `change_held_of` | The same for one change, only while its call still waits to leave (`pub_follow_waits_to_leave`). A call on its way is not held, however the channel is switched. A call that a "too many calls" answer sent back counts as paused until it leaves again. |
| `change_held_by_key` | The same as `change_held_by_channel`, and else a key store that is locked or gives no answer. For a post that is due. |
| `change_held_or_locked` | The same as `change_held_of`, with the key store. For a new text; a deletion does not name the store. |
| `change_held_words` | The cause in words. |

`CHANGE_HELD_QUEUED` is set by `posting_facts` for a post whose call has started and not left, while its own channel holds nothing: the bot
takes no call, for instance because another channel of the same bot asked for a pause.

It holds no state. Without alerts only a disabled channel holds something.
