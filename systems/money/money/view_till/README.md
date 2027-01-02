# money.view_till

Pure facts for days of a month that have sales and no event in the calendar, for the `till_days` block on `money_gaps` and `money_month`.
No sentence and no amount as text: those stand in `apps/club/face/blocks/till_days.json`.

- `view_till_find` scans days strictly before `tonight` using `costs_pick`, `costs_night_gather`, `costs_night_day_open`, and
  `costs_day_said`.
- Order: open days first (oldest first), then days already marked `MONEY_COSTS_DAY_IS_TILL` (oldest first).
- Days with any event (live, cancelled, or shifted off the calendar), days marked `MONEY_COSTS_DAY_IS_NIGHT`, days without sales, and open
  candidates that carry a non-salaried shift or an entry/bill on that day are left out.
- Part 1 (`VIEW_TILL_PART_OPEN`) emits only open days; part 2 (`VIEW_TILL_PART_ALL`) emits open days followed by till days.
- Columns: `id` (`YYYY-MM-DD`), `day`, `state` (`open` or `till`), `income_cents` (omitted if it overflows or exceeds
  9007199254740991 cents), `receipts`, `voided` (omitted when 0), and `to_night` (`night:YYYY-MM-DD`).
- It is a module only so that the border check lets the page read it; it reads, handles, and stores nothing.

Every loop is bounded by at most 31 days in a month.
