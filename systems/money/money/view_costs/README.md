# money.view_costs

The facts about the costs of one night, for the page "Money": what is known of the income, one row for each cost, the costs
below the result and the positions no cost names. The reckoning is that of `money.costs_night`; nothing here decides a
figure, and `costs_cents` is its own total. The words and what is left are in the documents `night_costs.json` and `night_left.json`
(`apps/club/face/blocks`).

- `known` of the night says whether what is left can be reckoned; `known` of a cost whether its amount is whole. Where it is
  false, `cents` is only the part that is known and `why` says what is missing, so no sum of them may stand without saying so.
- `beyond` says that there was more than can be counted: then no figure of the night is whole.
- `source` says where an amount comes from, or, with `salary`, `free`, `cancelled` and `only_till`, why it is nothing.
- `number_quarters` stands only where people or hours were counted.
- A page has room for about 15 costs with all their words, and a book holds up to 48. So `lines` has the 15 that matter
  most (not wholly known first, then the largest), `below` 3, and `more` and `more_below` have every other cost with its
  name and its amount. No cost is left out: one that is not known at all is named in `gaps` (8), or else in `more`.
- Each amount says whether it is `known` and whether it is `estimated`, above and below the result.
- A cost below the result also has `left_out`; its `source`, its `why` and its `number_quarters` are not told.
- `costs_cents`, `unknown_count` and `estimated_count` count every cost of the result, wherever it is named.
- A night with a figure outside what a page can hold (2^53) is refused as a whole.

It is a module only so that the border check lets the page read it; it reads, handles and stores nothing.

`view_costs_sheet_known` says whether anything is said for this one night: an entry, a bill, a shift of the list. A rate or a
usual number alone, which every night has, is not enough, and without a cost line nothing is known. Two events of one night whose two sources are
both weak (the usual crew, the rate alone) count as known all the same, because `costs_night` only says "several".
