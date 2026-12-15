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
| `event_count`, `row_count`, `unapplied` | 12 B | events and rows held; rows and events past the caps or without a place |

229,392 bytes. Every fact is kept by its key (an event by its id; a row by its event, position and slot) only when its
origin `time_us` (the head's) is at least the kept one's: an older fact arriving later changes nothing, and a tie goes to
the later delivery. A row set replaces the kept one; a drop keeps the row as dropped (it pays nothing), so an older set
arriving after it stays out. A removal keeps the event as removed in the same way; a removed event pays nothing until a
newer set. A row may come before its event: it counts once the event's night is known. This is what lets the five Venue
routes into Trade carry the `backfill` flag (route history, `lib/rt/evlink/README.md`): their history (imported records
carry `time_us` 0, the oldest) arrives once and after newer facts, and the fold ends in the latest state.

`supply_staff_pay_on(book, night)` gives the pay of a night: the sum of its rows' cents, the shifts and the events on it.

| File | Pins |
|---|---|
| `tests/supply_staff_test.c` | the module by value; pay adding up per event night; a row set again and dropped; older facts after newer ones; a newer drop and removal beating older history; a tie; rows before their event; a removed event; rows without a place and past the caps |
| `tests/supply_staff_fuzz.c` | random folds with random origin times (ties included) give each night the pay a plain newest-time model gives, and keep the counts within the caps |
