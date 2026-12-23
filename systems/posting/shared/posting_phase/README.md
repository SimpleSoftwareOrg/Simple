# posting_phase

Pure shared rule for `systems/posting`: whether an event is ahead, has begun or is over.

`posting_phase_of(start, end, now)` answers `AHEAD` before the start, `BEGUN` from the start on, and `OVER` from the end on. An end
that is unknown (0) or not after the start counts as 24 hours after the start. A start of 0 or less is unknown: such an event is
always ahead, so nothing of it is ever hidden.
