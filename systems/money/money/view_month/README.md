# money.view_month

The rows and words of one month's money, for the page "Money": the month, what came in, the costs of its nights, its
goods, its monthly lines, its investments and tips, the notes, and a row for each night. The reckoning is that of
`money.costs_month`; nothing here decides a figure.

It is a module only so that the border check lets the page read it; it reads, handles and stores nothing.

Every search is bounded: the lines of the book are looked up by a checked line number in its 48-line table, the notes
take the newest three incomplete nights from the 31-night table, the day's events scan the 512 calendar entries once
per night, and the list of monthly rows and investments each hold at most 48 entries.

All four cards of the page read `money.month`. The cards "Costs of the month", "Not in the result" and "The nights" are quiet: they
ask with `card` 1, 2 or 3 (the nights are away only in an empty month), and the answer has no row when that card has nothing to show, so neither the card nor its line is drawn.
The page reckons the month once for all four.
