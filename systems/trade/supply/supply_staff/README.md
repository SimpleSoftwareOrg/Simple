# supply.staff

The fold module of Trade's `supply` subsystem that keeps the staff pay of each night (feature plan R-8, F525), for the
contribution report. It folds kinds of `trade.foreign` routed in from Venue: the shift rows (`staff.shifts_row_set`,
`staff.shifts_row_dropped`, `staff.shifts_event_frozen`) and the calendar's events (`calendar.event_set`,
`calendar.event_removed`). It has no handlers and emits nothing.

## `supply.staff`

| Part | Size | Content |
|---|---|---|
| `events` | 1,024 × 24 B | an event by its id: its night (from its start, in local time by the EU rules) and whether it was removed |
| `rows` | 8,192 × 8 B | a shift row: its event, position, slot and pay in cents |
| `event_count`, `row_count`, `unapplied` | 12 B | events and rows held; rows and events past the caps or without a place |

90,128 bytes. A row set again for the same event, position and slot replaces the kept one; a drop removes it. A row may
come before its event: it counts once the event's night is known. A removed event pays nothing until it is set again.

`supply_staff_pay_on(book, night)` gives the pay of a night: the sum of its rows' cents, the shifts and the events on it.

| File | Pins |
|---|---|
| `tests/supply_staff_test.c` | the module by value; pay adding up per event night; a row set again and dropped; rows before their event; a removed event; rows without a place and past the caps |
| `tests/supply_staff_fuzz.c` | random folds give each night the pay a plain model gives, and keep the counts within the caps |
