# watch: what the club's program watches itself for

The plan of `lib/drv/rootwatch` for the club. Once a minute it turns the sums of the request times into the figures of
`systems/front/notify/watchrules` and pushes what that decides, `notify.watch_began` or `notify.watch_over`, into the front system.

- `clubd_watch_figures`: the hours, days and the last start of `lib/io/reqtime/sums`. A figure that is not known is
  `WATCHRULES_NOT_KNOWN`, not zero. The growth of a day is the difference between the largest size of the event file on that day and on
  the day before.
- `clubd_watch_piece`: once an hour the fixed tables of `tools/fill` are counted again, at most `CLUBD_WATCH_PIECE_BYTES` in a turn and one
  table at least, so that no turn is held up. The names are `state table`; they are the subject of an alarm about room.
- `clubd_watch_rooms_of`: the last count, for the page.

Nothing of this enters the event file but the two events, with the figure and the limit that decided.
