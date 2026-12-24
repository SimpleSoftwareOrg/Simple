# lib/ds/sharesplit

How much of an account's limit did each run use? A vendor's meter moves in whole points for all runs together, so each
movement is split among the runs of that time. Pure, whole numbers only, no clock. Shares are in parts per million (10,000
are one point). The list price is in any unit that stays the same, such as micro-dollars; it is no money that anybody paid.

## The split: `sharesplit_add`

In: two samples of one limit window, and for each run between them its list price. Out: one `sharesplit_part` for each run, in
the same order, and the sums. **Parts + `not_explained_ppm` are exactly the rise.**

- **Rise** = second sample - first sample. A fall of one point or more is a reset: the value after it is the rise. A smaller
  fall is a trembling meter and no rise, as in `tools/lake/usage/window`.
- **Split** by list price, rounded down. What the division leaves goes to the run with the highest price, of equal ones to the
  first.
- **Unknown price:** the run is named (`known` is false, counted in `runs_without_price`) and gets nothing. Its share is not 0
  but unknown, and the other runs may have got too much.
- **Not explained** is the whole rise when no run has a price above 0. It is also the part above twice of what this price
  usually gives, once the book knows that.
- **Too large** is refused with `false`, and nothing is written: a sample above 400%, or prices of more than 10^12 together.

**The caller** keeps the first sample and adds up the prices until `moved` is true. Then the second sample becomes the first
one and the prices begin at 0. Who takes a new pair while the meter stands still loses the work of that time. A reset after
which the meter already stands higher than before cannot be seen here: who knows of it gives 0 as the first sample.

## What a price usually gives: `sharesplit_expect`

The `sharesplit_book` (328 bytes, begins as zeros) holds the last 20 explained rises. There is one for **each window of each
account**, because a point of a short window is worth less than one of a week.

- **Expected share** = list price x the middle one of the 20 rises for each unit of price, rounded down. Of two in the middle
  it is the lower. With fewer than 5 rises it is unknown, and then no rise is cut either. A price above
  10^12 has no expected share.
- **Entered** is the explained part of a rise with its price. So one strange rise changes little, and after a lasting change
  of the vendor a full book follows: upwards by at most twice for each 11 rises.
- **Not entered** is a rise beside a run with unknown price, or after a fall of the meter: there price and rise do not belong together.

## Tests

| Test | Covers |
|---|---|
| `sharesplit_parts_test` | split, remainder, unknown prices, a rise without a run |
| `sharesplit_rise_test` | reset, trembling and standing meter, what is entered, the largest numbers |
| `sharesplit_expect_test` | the middle, the last 20, fewer than 5, more than twice |
| `sharesplit_fuzz` | 48 random steps on one book against a second computation in 128 bits: parts and rest are the rise |
