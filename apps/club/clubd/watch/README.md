# watch: what the club's program watches itself for

The plan of `lib/drv/rootwatch` for the club. Once a minute it turns the sums of the request times into the figures of
`apps/club/clubd/watchrules` and pushes what that decides, `notify.watch_began` or `notify.watch_over`, into the front system.

- `clubd_watch_figures`: the hours, days and the last start of `lib/io/reqtime/sums`. A figure that is not known is
  marked so (`known`), it is not zero, and when the clock is more than a minute behind
  the last row of the sums, none is known. The growth of a day (`timesums_grown`) is the
  difference between the last size of the event file on that day and on the day before, for 24 hours when more time lies between them. The sizes
  are written once an hour. Offline is the time that the last start left the club away: not known after an end without a
  stop, and 0 a day after the start and after an application was exchanged in the running program, which takes no time.
- `clubd_watch_piece`: once an hour the fixed tables of `tools/fill` are counted again, at most `CLUBD_WATCH_PIECE_BYTES` in a turn and one
  table at least, so that no turn is held up. The names are `state table`; they are the subject of an alarm about room. Tables whose
  names begin alike up to a dot (`menu.tools`, `menu.actions`) fill for one cause and are one subject, `state menu`, with the fullest of them.
  `tests/clubd_watch_test.c` holds that every name fits into an event.
- The counts live in the room that the program gives (`root_watch_plan.room_bytes`, `clubd_watch_rooms`), so the plan holds no memory of its own and is the same in
  the linked club and in the one from a file. The systems are found by name in the application that the host runs.

Nothing of this enters the event file but the two events, with the figure and the limit that decided.
