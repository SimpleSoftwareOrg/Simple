# money.costs_night

Pure functions: the reckoning of one night from the book of `money.costs`, the calendar and shifts of `money.venue` and the
sales. Income (with and without VAT, tips apart), one row for each cost line that says something, shifts at positions no line
names, the sums and what is left. Which source counts is decided by `money.costs_rules` alone. No events, no clock, no words.

- The caller owns the picked list (`costs_night_pick`, or one pick for a whole month) and the scratch.
- `costs_night_took_place` decides whether a day counts as a night: a live event says yes; all cancelled says no; with no event, `MONEY_COSTS_DAY_IS_TILL` says no, else sales say yes.
- `costs_night_day_open` is true when sales are present, there is no event at all, no shift that counts, nothing said of the day, and no entry and no bill of the book on that day (one pass over the entries, only when otherwise open).
- Shifts frozen for a cancelled event count as a live night if the event is later removed from the calendar.
- On a night or event that does not take place, what is real or billed counts and an estimate is left out: the row says
  `COSTS_NIGHT_FLAG_LEFT_OUT`.
- Only rows in the result hide "left": an unknown investment does not. A row not known keeps its known parts in the sum.
- An event is on the night of its calendar start; one that left the calendar on the night its shifts were frozen, else the day of the newest entry or share that names it.
- Hours of a shift are rounded to the nearest quarter. A monthly line is no row of a night; `costs_night_month_row` gives its row
  for `money.costs_month`, by the same rules.
- More than 8 events or 64 manned shifts: per-person-event lines, door shares, entered or billed rows and loose shifts are all counted; other rows that the shift list would feed are not known (`COSTS_NIGHT_WHY_LIMIT`), and "left" is not known (`COSTS_NIGHT_LEFT_LIMIT`). Past 32 loose positions, extra positions are counted in `n_loose_unlisted` and their pay stays in `loose_pay_cents`.
- The book must come from the fold of `money.costs`: the rules do not guard amounts the fold refuses.
