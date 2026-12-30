# posting_channel_mode

Pure shared rule for `systems/posting`: which mode of a channel counts.

Two events name a mode, `editorial.channel_set` (the setting) and `editorial.channel_desc` (the descriptor). Each fold keeps one byte that
holds what both said and which of them spoke last, and asks here. Nobody decides from one of the two events alone.

A channel goes by the API only when no side says otherwise. If one side says by hand or desk, that counts, whichever event came last. If one
says by hand and the other desk, the later one counts. A side that never spoke has no say. So one call takes a channel off the API, and both
sides must agree to put it back. Old logs are read by the same rule.

`posting_channel_mode_of(said)` gives the mode, 0 when nobody spoke. `posting_channel_mode_held_by(said)` tells which side alone keeps the
channel off the API while the other side says API, so that an answer and a row can name the one call that ends it.

`posting_channel_mode_service(last, mode, named)` gives the service of a channel after a descriptor. A descriptor by hand or desk that names
no service leaves the last one, so that the answer of a call that is still out is noted. One that says API names the service itself, also
when that is none. The mode is the descriptor's own, not the one that counts: the result then does not depend on when the setting spoke.
The module that sends and the module that looks both ask here.

What happens to a message that waits at such a change is decided here too, so that the page says what the next tick does:
- `posting_channel_mode_hands_over(mode)`: what waits in the queue goes to a person. `chan_sync` marks its items by it, `posting_book` its messages.
- `posting_channel_mode_keeps_back(change, due_utc)`: the channel is back at its API and the time of a planned post came before that. `schedule`
  keeps the post back and reports it as missed, `posting_book` marks it.
