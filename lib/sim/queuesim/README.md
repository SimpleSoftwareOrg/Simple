# lib/sim/queuesim

For the tests of a system that uses `outcall.queue`: drives the queue of the real plan of the system from full to empty, over a restart.

`queuesim_run(place, result)` works on the plan and the static states of `place->system` (it clears them first):

1. the system starts; 16 stored `outcall.want` records, spread over the services 1 to `services`, fill the queue;
2. one tick sends;
3. the log is folded again from its first record, then the system starts again;
4. ticks run, 60 seconds missed before each, until the queue is empty. A call in flight gets no answer and ends as lost.

`result` says how many calls went in the first tick and at most in one tick, whether the queue was the same after the
replay, how many calls were left after the restart, and at the end how many of the 16 went and ended exactly once, how many
went out of order (in their service or in their tick) and how many are left. `others` counts the calls and ends of calls
that the system asked for by itself.

It answers false, and runs nothing, for a system without an `outcall.queue` in the scope of `want`, for no service and
for more services than the queue has. One run at a time: the log and the scratch are static.

| File | Checks |
|---|---|
| `tests/queuesim_test.c` | the places that are refused |

The runs themselves are in the tests of the systems: `inbox_line_test`, `posting_line_system_test`, `front_line_test`,
`outside_line_test`.
