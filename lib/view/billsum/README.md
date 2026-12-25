# lib/view/billsum: the money of one bill

Pure arithmetic in whole cents: no clock, no state, no floating point, no allocation. A refused call changes nothing it was
given. `billsum_cases.tsv` is one table of cases for the server and, later, for the page: a word, the numbers that go in, the
numbers that must come out. The first number out is the answer (`billsum_answer`), except for `notes`, which has none.

| Call | What it does |
|---|---|
| `billsum_line_cents` | price x pieces less a whole percent, rounded once for the line, half a cent up |
| `billsum_add_line` | adds a line to a total that began as all zero |
| `billsum_set_tip` | sets the tip; it replaces the one before; 0 takes it away |
| `billsum_suggest_tips` | three sums near the owner's rates: ends in 0.50, each at least 0.50 above the one before |
| `billsum_change` | what goes back from the money given |
| `billsum_notes_above` | the one or two smallest notes that pay the sum alone, for "from 20: 8.00" |
| `billsum_share` | part number `part` of an even split; the first parts carry the cents left over |

- **A free drink** has a reason (house 1, staff 2, performer 3, spilled 4), pieces and no price: it counts pieces and no cent.
- **The tip** is part of what is due and never part of the turnover.
- **A discount** is a whole percent on the line. So a price for one piece never needs more than four decimals, and a till that
  keeps five gets the same line sum.
- **Limits:** 64 lines, 1 to 99 pieces, a price of 0.01 to 1,000.00, 0 to 99 percent off, 10,000.00 turnover, a tip of at most
  500.00, 64 parts, at most 200.00 more given than the largest bill.
- A sold line that rounds to nothing is refused, and so is a split with less than one cent for each part.
- `billsum_suggest_tips` gives fewer than three sums when the next one is over 500.00.
