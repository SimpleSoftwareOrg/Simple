# mix.attend

The module of `trade.mix` that answers the attendance tools (feature plan R-6, F516). It reads `mix.book` (`mix.sales`) and `mix.schemes` (`mix.scheme`)
and keeps one selector, `mix.entries`: the explicit list of entry products, folded from `mix.entries_set`, which it emits
itself. It leaves every other tool alone, and the other modules leave these three alone. `money list` is not changed
(decision D6); `list_sales_nights` is the range view.

| Tool | Arguments | Answer |
|---|---|---|
| `list_sales_attendance` | `date` (required), `hour` 0..23 | the visitors (paid and comps); which entry products count; per entry product and unit price, the paid quantity and revenue; other free lines; income, bar income and receipts, and each per visitor |
| `list_sales_nights` | `from_date` and `to_date` (required, at most 62 nights; the old `from`, `to` are still read) | one line per night with counted receipts: visitors (paid, comps), income, bar income, receipts, income and bar income per visitor; then the total over the range |
| `set_sales_entries` | `products`: a list of 0..8 distinct point-of-sale product numbers (required) | emits `mix.entries_set` and names each product, or says it is not in the menu; the list replaces the one set before; an empty list leaves the category alone |

## Rules

- Entry products (decision D5): every menu item with a point-of-sale category named exactly `Вход` among its first four, plus the menu
  items whose point-of-sale numbers are in the list set with `set_sales_entries`. Each answer says how many were listed
  and how many products count, and says plainly when no entry product is known. The menu is the current one: moving a
  product into or out of `Вход` changes the attendance of past nights too.
- The sums count the night's receipt rows with lines and status normal (as `mix.views`); tip lines are left out of
  everything. With `hour`, only the receipts completed in that hour count.
- Paid: entry-product lines with a non-zero line total, per product and unit price (the first 64 product-price pairs of
  the answer; further pairs are counted in the totals and said). Comps: entry-product lines of 0 cents on the door till.
  Other free lines: every other line of 0 cents (an entry product at 0 on the bar till, a free non-entry product).
- Each paid ticket stands for the visitors its night's price scheme gives it (`mix.scheme`): the night's own scheme, else the
  scheme of the series of the one event on that night. Where two rows fit a ticket equally, the visitors are a range and
  so are the figures per visitor. A ticket no row fits counts 1 and is marked "not in the price scheme"; with no scheme,
  or with two events whose series each have one, every ticket counts 1 and the answer says so. A comp counts 1 unless a row
  names its product. A returned ticket takes its visitors back. The schemes are today's, so past nights follow them too.
- Visitors = paid + comps. Income and bar income are receipt totals without the
  tips (`mix_sales_amounts_of`); whole-receipt discounts are said on their own line. A deleted line counts nowhere.
- Per visitor: income and bar income in EUR and receipts, in hundredths, rounded down; with no visitors the answer says
  "no visitors" instead.
- A receipt whose lines have left the line ring is counted as a receipt, its lines are left out of the sums, and the
  answer says how many receipts that was.
- A nights answer stops its night lines before it passes 24,000 characters and says the night to ask again from; the total
  always covers the whole range.
- Only a person may set the entry products; a reader or a logged caller may read both views.
- The fold leaves out a stored list whose count is above 8 or that holds a zero or repeated number in its first `count`
  places.

## The door table of one night (`mix_attend_sheets.h`)

`mix_attend_door_collect` writes `mix_attend_door_table` for a page: one row (`id` is the night) with the lists
`words`, `lines` and `totals`. Every column but `id` is of the money class. The caller gives a scratch of its own, the
figure Money has for the door (`door_cents`), `open` (the night can still grow) and `money_unknown`. Entry products and
visitors follow the rules below, from the same code. Ticket and difference lines are of door-till receipts only.

- `lines` in this order: the tickets per product and unit price, most money first, at most 40, each with `count_words`;
  the others are one line, `Other tickets` (past 256 different product-price pairs a further pair goes there whatever its
  sum). Then `Free entries` and `Visitors`, without a figure; then the differences.
- `Free entries` and `Visitors` are the figures `list_sales_attendance` gives for the night, so over every till (free
  entries are of the door till, as there); a range reads `120 to 124` where the price scheme leaves it open.
- A difference stands only when not 0: `Not from tickets`, `Discounts`, `Receipts above their lines`, and `Not broken
  down` (below 0: `More sold than Money has`). **All tickets plus all differences equal `door_cents`**, the one line of
  `totals` (but for a figure within 2^56 of the ends of int64). `totals` is empty when there is neither a ticket nor money.
- `words` says `So far` for an open night, then what the lines do not: that the figures are not known, that there is no
  price scheme, receipts without lines (so the visitors can be more), entry tickets sold at the bar or another till
  (their money is under Bar or Other tills).
- `No tickets were sold.` stands only where receipts of the night have lines, none is missing them and Money has 0 for the
  door. With `money_unknown`, or with neither counted visitors nor that, `words` says only that what was sold is not
  known.

## Files

| File | Content |
|---|---|
| `mix_attend.h` | the entries book (48 bytes, pinned), the totals, the scratch and the module |
| `src/mix_attend_on.c` | the checks, the argument reader, the dispatch and the reply |
| `src/mix_attend_args.c` | the arguments of each tool |
| `src/mix_attend_entries.c` | the fold of `mix.entries_set`, the entry products of the menu and the rule line |
| `src/mix_attend_scheme.c` | the scheme line of a night, the visitors per ticket of a price, the count of nights without a scheme |
| `src/mix_attend_scan.c` | the sums over the nights, per night and per product and price |
| `src/mix_attend_answers.c`, `src/mix_attend_text.c` | the three answers and their shared pieces of text |
| `src/mix_attend_glue.c` | the tables, the reads and the emit helpers |
| `tests/mix_attend_bench.*` | the bench (`mix.sales`, `mix.attend` and `mix.scheme`, the book preset) and an invented night with a `Вход` category |
| `tests/mix_attend_night_test.c` | attendance by value: the category, an hour, a list added to the category, no entry product, an empty night, lines out of the ring, a part quantity |
| `tests/mix_attend_range_test.c` | nights by value with the total, one night, no sales, 62 nights allowed and 63 refused, lines out of the ring, a listed product outside the category |
| `tests/mix_attend_set_test.c` | the book layout, a set sent, named and folded, the fold driving the next answer, an empty list, callers, refusals, malformed lists left out |
| `tests/mix_attend_scheme_test.c` | visitors per ticket from a night's and a series' scheme, the night winning, a range, two events, a returned ticket, a comp, the range view |
| `tests/mix_attend_args_test.c` | every refusal of the two views with its text; other tools not answered; readers may read |
| `mix_attend_sheets.h`, `src/mix_attend_sheet*.c` | the door table of one night: the columns, the sums, the rows |
| `tests/mix_attend_door_test.c`, `tests/mix_attend_door_fuzz.c` | the door table by value; the sum rule over wild books |
