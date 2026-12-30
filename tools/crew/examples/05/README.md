# A timer: something happens after a time without an event

`lamp.watch` sends `lamp.quiet` once when nobody turned a lamp for 600 seconds.

**Use this form** for every "after so long". No module has a clock. It sends `clock.wake` with the seconds until it wants to look,
and gets one `clock.tick`. The state holds the second at which the wait ends, never a count of ticks: ticks come when they are asked
for, not every second.

**The usual mistake:** the fold of `clock.tick` does not set `wake_s` back to 0. The module then believes that its old wake is still
coming, the next turn asks for nothing, and `lamp.quiet` does not come.
`a_turn_after_the_quiet_asks_again` turns red.

- `wake_s` remembers the wake that was asked for, so a second turn does not ask again.
- A wake from before a restart is gone, so while a wait runs the module asks anew at `rt.started`. The clock driver also ticks once
  by itself after each start; the module does not rely on that.
- At a tick or a start without a known time the wait goes on, and the module looks again after 60 seconds. A turn without a known
  time begins no wait and ends the one that runs: `lamp.quiet` then comes only after a later turn with a time.
- When the clock was set back to before the turn, the wait ends at the next tick.

`src/lampwatch_on.c` and `src/lampwatch_fold.c` are what you think about; the glue is form. This example has more than 100 lines,
because a timer needs three handlers and five folds.
