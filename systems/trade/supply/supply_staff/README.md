# supply.staff

The fold module of Trade's `supply` subsystem that keeps the staff pay of each night (feature plan R-8, F525), for the
contribution report. It folds kinds of `trade.foreign` routed in from Venue: the shift rows (`staff.shifts_row_set`,
`staff.shifts_row_dropped`, `staff.shifts_event_frozen`) and the calendar's events (`calendar.event_set`,
`calendar.event_removed`). It has no handlers and emits nothing.

## `supply.staff`

| Part | Size | Content |
|---|---|---|
| `events` | 1,024 × 32 B | an event by its id: its night (from its start, in local time by the EU rules), whether it was removed, and the origin `time_us` of the fact that set them |
| `rows` | 8,192 × 24 B | a shift row: its event, position, slot, pay in cents, whether it was dropped, and the origin `time_us` of the fact that set them |
| `missed` | 4,568 B | a bit per night from 2000 on: an event of that night found no room, so its staff is not here |
| `event_count`, `row_count`, `unapplied` | 12 B | events and rows held; rows and events past the caps or without a place |

233,960 bytes. Every fact is kept by its key (an event by its id; a row by its event, position and slot) only when its
origin `time_us` (the head's) is at least the kept one's: an older fact arriving later changes nothing, and a tie goes to
the later delivery. A row set replaces the kept one; a drop, a row marked `STAFF_ROW_REMOVED`, or a row with nobody on it (`person == 0`) keeps
the row as dropped (it adds no cost, is no shift of the night and is not counted as without pay), so an older set arriving
after it stays out. A newer assigned row replaces an open one and counts from then on. A removal keeps the event as removed
in the same way; a removed event pays nothing until a newer set. A row may come before its event: it counts once the event's
night is known. This is what lets the five Venue
routes into Trade carry the `backfill` flag (route history, `lib/rt/evlink/README.md`): their history (imported records
carry `time_us` 0, the oldest) arrives once and after newer facts, and the fold ends in the latest state.

When the book is full, a row of a held event marks that event (`rows_missed`), and an event that finds no room marks its
night in `missed`. The marks stay, also when the event is removed or moved later or had no shifts:
once the book is full it cannot know better, so a marked night may be right.

`supply_staff_pay_on(book, night)` gives the pay of a night: the sum of its rows' non-negative cents, the shifts and the
events on it, how many of those shifts carry no pay (`pay_cents < 0`, such as `STAFF_PAY_NONE` = -1; a real 0 is paid and
is not counted there), and `missed` when the book had no room for an event or a shift of it. A shift with no pay adds
nothing (never -1), because the position pay and default shifts are not routed to this book; the report then says how
many shifts have no pay in this book and that the contribution may be too high.

| File | Pins |
|---|---|
| `tests/supply_staff_test.c` | the module by value; pay adding up per event night; a row set again and dropped; removed and unassigned rows ignored and older ones kept out; older facts after newer ones; a newer drop and removal beating older history; a tie; rows before their event; a removed event; rows without a place and past the caps; the night of an event or a row without room is marked; shifts with no pay add nothing and are counted, while a real 0 is not |
| `tests/supply_staff_fuzz.c` | random folds with random origin times (ties, `STAFF_PAY_NONE`, `STAFF_ROW_REMOVED` and `person == 0` included) give each night the pay, shift count and no-pay count a plain newest-time model gives, and keep the counts within the caps |
