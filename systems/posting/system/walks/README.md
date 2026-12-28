# posting system walks

Short event-sourced stories of the posting system, played and judged by the walk kit.

`tests/posting_walk_held.c` adds the letters `5` to `9` and `0` for a post without an event. They change the public
event of its week, or add another event with `0`; `tests/posting_walk_held_runner.c` plays each start and change with
each act of the weekly runner and the six new letters.

## Bounds of the searches

- Each held case runs the base story and one continuation per act in the fixed `HELD_ACT_TOTAL` (45) set; there is no
  nested search or repeated scan of a growing input.
- `posting_walk_held_runner.c` loops over that fixed act set and scans no text from outside.
- `tests/posting_walk_held_plain_test.c` scans the fixed `WALK_REPLY` reply text: the outer line loop advances by each
  line and the inner line search stops at the line end, so the work is linear in the reply length. Its event name lookup
  stops after the fixed `POSTING_CONTENT_EVENTS_CAP` seats.
