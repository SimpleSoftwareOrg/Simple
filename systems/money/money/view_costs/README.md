# money.view_costs

The columns and words of the costs of one night, for the page "Money": what is left, what is missing and one row for each
cost. The reckoning is that of `money.costs_night`; nothing here decides a figure.

It is a module only so that the border check lets the page read it; it reads, handles and stores nothing.

`view_costs_sheet_known` says whether anything is said for this one night: an entry, a bill, a shift of the list. A rate or a
usual number alone, which every night has, is not enough, and without a cost line nothing is known. Two events of one night whose two sources are
both weak (the usual crew, the rate alone) count as known all the same, because `costs_night` only says "several".
