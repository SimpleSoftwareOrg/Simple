# money.costs_rules

Pure functions over the state of `money.costs`: which source counts for a line, a night or event and a part, the rate of a day,
positions, the usual crew, the shares of a bill and what a new bill must not cover. No events, no clock, nothing of another system.

The shifts of a person on a monthly pay (kind 38) are left out of every line per person or per hour; where only such
people stand, the shift list says a real 0.

`costs_day_said` reads the compact day table (kind 40, `COSTS_DAYS_CAP` 480, days from `MONEY_COSTS_DAYS_FIRST` 18262):
0 when nothing was said, 1 for only the till, 2 for a night.
