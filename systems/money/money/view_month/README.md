# money.view_month

The facts of one month's money, for the page "Money": amounts in cents, counts, days, switches and states. No sentence and no amount as
text: those stand in the documents `apps/club/face/blocks/month_left.json`, `month_nights.json`, `month_lines.json` and `month_below.json`, and
income minus cost is taken there. What the nights, the goods and the monthly lines cost is reckoned by `money.costs_month`; nothing here decides a figure.

What is not known is left out and arrives as not known, never as 0 (also an amount beyond 9007199254740991 cents, which no page can hold exactly).
`known`, `whole`, `income_whole`, `so_far`, `estimated` and the `costs` of a night say how far an amount may be trusted, and `beyond` that something passed a limit.
The server chooses which nights and lines stand alone (the newest 12 nights, the largest lines, and always what is not known) and adds up the
others in `earlier`, `more` and `more_below`, because the page never gets those rows. `nights_count` (both on the month and on `earlier`) counts only rows with `took_place` true; an only-the-till day row sets `only_till` true, omits `cost_cents` when no real cost or gap stands, and uses `costs` `"till"`. `unfinished` holds the newest three nights that are not
complete and `further_count` the rest.

It is a module only so that the border check lets the page read it; it reads, handles and stores nothing.

Every search is bounded: the lines of the book are looked up by a checked line number in its 48-line table, `unfinished`
takes the newest three incomplete nights from the 31-night table, the day's events scan the 512 calendar entries once
per night, and the list of monthly rows and investments each hold at most 48 entries.

All four cards of the page read `money.month`. The cards "Costs of the month", "Not in the result" and "The nights" are quiet: they
ask with `card` 1, 2 or 3 (the nights are away only in an empty month), and the answer has no row when that card has nothing to show, so neither the card nor its line is drawn.
The page reckons the month once for all four.
