# money.costs_month

Pure functions: the reckoning of one month from the nights of `money.costs_night`, the costs paid by the month and the goods
the caller hands in. No events, no clock, no words.

- One pick for the whole month; each day is reckoned by `costs_night_reckon`, a monthly line by `costs_night_month_row`.
- A night row for each day up to tonight that has taken place or has a real cost (rows newest first).
- Sales on a day whose events are all cancelled are a row too (`took_place` false): money that came in is not dropped. A day marked only the till with no event gets `took_place` false and `only_till` true; neither is counted in `n_with_income`, `n_tips_known` or `n_tips_unknown`, while its income and tips stay in the sums. `n_nights` stays the length of the `night[]` row table.
- Nights to come (a later day with a live event, tonight without sales) are only counted. What is entered for them, or for a later day
  without an event, waits in `ahead_cents` (investments in `ahead_below_cents`), apart from every other sum. A usual cost waits unsaid.
- A monthly line set up without an amount for the month is a row not known, unless it comes once, has ended or begins later.
  It is missing from the month it was added in (`added_day`), or from the first month something was said for, if that is earlier.
- A monthly line counts whole from the 1st. Investments stand below, tips apart; neither is in the result.
- The result is given although something is missing; `gaps` and the counts say what. Without the VAT of a night there is none.
- A night with sales whose till is not read to its end (`money_sales_shared_night_final`, as the card of the night asks) has
  `final` false; the month then has `GAP_NOT_FINAL` and counts it. "So far" is `open` or `n_not_final != 0`.
- `n_incomplete` counts the nights that add a gap themselves (not `GAP_NOT_FINAL`). A day with nothing but an investment is no
  night row; it stands in `below`.
- `n_tips_unknown` counts the nights brought over as totals: they have no tips, so `tip_cents` is without theirs.
- With no cost line entered there is no result (`left_known` false); income, nights and tips are there.
- Goods known count and make the month "estimated"; goods not known leave the figure without them.
