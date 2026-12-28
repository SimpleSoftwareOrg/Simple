# money.costs_night

Pure functions: the reckoning of one night from the book of `money.costs`, the calendar and shifts of `money.venue` and the
sales. Income (with and without VAT, tips apart), one row for each cost line that says something, shifts at positions no line
names, the sums and what is left. Which source counts is decided by `money.costs_rules` alone. No events, no clock, no words.

- The caller owns the picked list (`costs_night_pick`, or one pick for a whole month) and the scratch.
- A night whose events are all cancelled has not taken place. A day with no event at all is reckoned like any night.
- An event is on the night of its calendar start; one that left the calendar on the night its shifts were frozen, else the stored day.
- Hours of a shift are rounded to the nearest quarter. A monthly line is no row of a night.
- More than 8 events or 64 manned shifts: rows the shift list would feed are not known, and "left" is not known.
- The book must come from the fold of `money.costs`: the rules do not guard amounts the fold refuses.
