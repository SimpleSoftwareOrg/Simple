# money.view_month

The rows and words of one month's money, for the page "Money": the month, what came in, the costs of its nights, its
goods, its monthly lines, its investments and tips, the notes, and a row for each night. The reckoning is that of
`money.costs_month`; nothing here decides a figure.

It is a module only so that the border check lets the page read it; it reads, handles and stores nothing.

Every search is bounded: the lines of the book are looked up by a checked line number in its 48-line table, the notes
take the newest three incomplete nights from the 31-night table, the day's events scan the 512 calendar entries once
per night, and the list of monthly rows and investments each hold at most 48 entries.

The four cards of the page are not quiet: they all read `money.month`, which always has a row, so a quiet card would never
count as having nothing, and a read of its own for a card would reckon the month once more.
