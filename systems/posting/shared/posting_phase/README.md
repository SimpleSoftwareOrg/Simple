# posting_phase

Pure shared rule for `systems/posting`: whether an event is ahead, has begun or is over.

`posting_phase_of(start, end, now)` answers `AHEAD` before the start, `BEGUN` from the start on, and `OVER` from the end on. An end
that is unknown (0) or not after the start counts as 24 hours after the start. A start of 0 or less is unknown: such an event is
always ahead, so nothing of it is ever hidden.

`posting_phase_start_of(event_id, start)` gives the start that ends a post: 0 when the post has no event, because its time is only the time it
was written for. Everything that asks whether a post is over or its event has begun takes the start from here. `posting_phase_never_starts(event_id)`
is the same question without a time: a caller that lets a post out because nothing ends it asks this one, never "is the start 0", which an
event with an unknown start would answer too.
