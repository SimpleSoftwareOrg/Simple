# posting_stops

Pure shared table for `systems/posting`: from when to when each of 16 channels was switched off or stopped after a failure.

- `posting_stops_switch`, `posting_stops_halt` and `posting_stops_resume` note a switch, a halt and a new key in log order.
- `posting_stops_pause` notes that a channel answered "too many calls" and how long it wants to be left alone; the longest wait holds.
  `posting_stops_pause_left_s` says how many seconds of it are left.
  `posting_stops_serves` notes the service of the channel; another service than before ends the pause. A pause is no stop: `posting_stops_at` does not name it.
- `posting_stops_at(stops, channel, utc)` answers what held at that second: `OFF`, `HALTED` or `NONE`.

- `posting_stops_key_*` note why a channel gets no key: the store is locked or away (all channels), or a request of one channel got none
  (`missed`). The store open again frees a channel, unless it missed its key twice although the store was open; a key that came frees it.
  A wait for a key is no stop either.

A zeroed table means that every channel is switched off since ever: a channel that was never switched on is off. A halt or a new key
of a switched off channel changes nothing. Switching on ends a halt. The present stop and the last 4 ended ones are kept (1,920
bytes); an older one is forgotten and answers `NONE`. A stop with an unknown time covers no second. So a gap in what is known never
claims a cause: the caller then says only what it knows.
