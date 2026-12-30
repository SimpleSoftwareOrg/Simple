# mix.views

The module of `trade.mix` that answers the four sales tools (feature plan R-5, F514). It reads `mix.book` (`mix.sales`)
and keeps no state. `mix.status` answers `get_sales_status` and `mix.backfill` answers `backfill_sales_lines` (F515); each leaves these four alone, and
`mix.views` leaves theirs alone.

| Tool | Arguments | Answer |
|---|---|---|
| `list_sales_receipts` | `date` (required), `register` (`door`, `bar`, `other`), `hour` 0..23, `offset` 0..16,384 | the night's receipts by completion time (then by number): time, till, number, total, payment split and tip from Money, refund and status, then each line: quantity, product, category (or "tip"), unit price, line total |
| `list_sales_products` | `date`, or `from_date` and `to_date` (at most 62 nights; the old `from`, `to` are still read); `category` (a category name) | per product, by revenue: quantity, revenue, share of the total; the header gives the total and the bar income |
| `list_sales_categories` | `date`, or `from_date` and `to_date` | per category (and "no category"): quantity, revenue, share of the total; comps at the door; tips |
| `list_sales_hours` | `date` (required) | per hour from noon to noon, the total and each category's quantity and revenue |

## Rules

- A night is `eutime_night` with base offset 7,200 (Money's nights). Dates are YYYY-MM-DD, nights 2000-01-01..2099-12-31.
- The sums count receipt rows with lines and status normal; deleted, open, temporary and other receipts are listed by
  `list_sales_receipts` but not summed. Tip lines are summed apart, as tips.
- Income and bar income are receipt totals without the tips (`mix_sales_amounts_of`); a receipt whose total is not known
  counts its lines. Products, categories and hours stay at line prices. When whole-receipt discounts make the two differ,
  products, categories and hours say the discounts, on how many receipts of which till, how many at each rate (the discount
  over the receipt's lines without tips, to the nearest percent), and the income by receipt totals. A discount is an
  ordinary sale, not a mismatch; the answer gives its rate, never whose it was. A total
  above its lines (an answer cut at 64 lines, a surcharge) is said apart.
- A deleted line is listed as deleted and counts nowhere.
- When the bar receipts that have both lines and Money's payment disagree (the receipt totals, tips included, against
  cash + card + other, which include the tip too), the products view adds a mismatch line.
- Comps are door-till lines of 0 cents, counted by quantity.
- A receipt with a completed payment and no lines read (a night before the sales detail began) is counted on its own line and
  in no sum; "No sales" is said only when there is neither. A voided or open receipt with no lines is listed as known from
  Money only and is not counted.
- A receipt whose lines have left the line ring is said ("lines no longer kept") and left out of the sums, with a count.
- A receipt that has more lines than were read (`MIX_ROW_MORE`) says so under its lines, and the sums say how many such receipts
  they hold.
- Shares are hundredths of a percent, rounded down. A quantity that is whole shows as a whole number, else with two places.
- A receipts answer stops before a receipt once 24,000 bytes are shown, or sooner when adding the next receipt (and its continuation line, if more follow) would pass 32,767 bytes, and says the offset to continue with. It always shows at least one receipt; if that receipt alone does not fit, it shows its head line, says how many lines were not shown, and continues with the next receipt if more follow.
- The plan's "share of bar income" per product is a share of the total instead: door products have no bar income.
  `event_id` for receipts waits for the calendar link.

## Operations (F517)

All sales detail is read through the connector's `sales` actions; only `backfill`, `set_entries` and
`set_scheme` change anything.

- **Detail starts at the deploy.** Receipt lines are kept only for nights read since sales detail went live. An
  earlier night shows its payments alone: `receipts` marks them "payment only" (or "known from Money only" when voided
  or still open), and the other views say how many receipts have no lines read. Ask `backfill` with `from_date` and `to_date` (at
  most 92 nights, the last one over), then read `status` ("Backfill nights with lines: N of M") until every night is in.
  It reads one call every 6 s, never while an event runs, so about 400 receipts take under an hour; it changes no money
  figure. A new request replaces the one running.
- **A night is complete** when `receipts` for that night lists as many receipts as Money's `get` or `list` counts for
  it (voided and open receipts are listed but not summed).
- **Checking a night against Money** (`money get` or `money list`, same night):
  - income and bar income in `attendance`, and the bar income in `products`, are receipt totals without tips and equal
    Money's;
  - the sums per product, category and hour are at line prices. Where they are higher, a "Discounts" line gives the
    amount, the receipts per till and the rates, and "Income by receipt totals" gives the figure to compare;
  - a discount is an ordinary sale. DJs get 50% off at the bar, so receipts at 50% are expected. A receipt shows only
    its rate: the point of sale records no reason and no customer, so the answer never says whose discount it was;
  - `products` shows a mismatch line only when the bar's receipt totals and its payments disagree; `receipts` with
    `register` `bar` finds the receipt;
  - Money's cash + card + other is income plus tips, and Money's tips equal the tip lines `categories` lists apart.
- **Attendance** counts every product with a point-of-sale category named exactly `Вход`, in any of its first four,
  plus the products listed with `set_entries` (`mix.attend`). The categories are today's: moving a product into or out
  of `Вход` changes past nights too. Comps are entry products at 0 on the door till; other free lines are shown apart.
  `nights` is the range view; Money's `list` is not changed (decision D6).
- **Visitors per ticket** follow the price schemes (`mix.scheme`): `schemes` lists them and the coming series without one,
  `set_scheme` sets one for a series or for one night, and an empty `rows` removes it. A night's scheme wins over its
  series. It changes the visitors counted, on past nights too, and no sales figure. Two rows with the same price and no
  product cannot be told apart, so the count is a range: give each its own product. Without a scheme a ticket is 1 visitor.

## The bar table of one night (`mix_views_sheets.h`)

`mix_views_bar_collect` writes `mix_views_bar_table` for a page: one row of facts (`id` is the night) with the lists `groups`
and `products`. Every column but `id` is of the money class. The words, the differences and the total are in the document
`night_bar.json` (`apps/club/face/blocks`). The caller gives a scratch of its own, the figure Money has for the bar without
tips (`bar_cents`), how many groups and products to list (1 to 40 each), `open` (the night can still grow) and
`money_unknown`. It is apart from the tools above, which keep their texts and sum all tills.

- Only bar-till receipts with lines, status normal, count; tip lines and deleted lines do not.
- `sold` is `known`, `none` (the bar sold nothing) or `unknown` (`money_unknown`, or no receipt with lines): then every
  figure but `bar_cents` is not known and both lists are empty.
- `groups` at line prices, by amount then name; `products` by amount, then by place in the menu, each with `sold_milli`
  (thousandths). Past the number asked, the others are together in `other_groups_cents`, `other_products_cents` and
  `other_products_milli`, so both have the same sum. A group without a name has none; a product without a name has its `inventory`.
- **All groups, less `discount_cents`, plus `above_cents`, equal `receipts_cents`**; `bar_cents` less `receipts_cents` is what
  is not broken down (receipts without lines, or whose lines have left the ring), or, below 0, more than Money has. Only a
  figure within 2^56 of the ends of int64 saturates and breaks this.
- `mix_views_sheet_test` checks that these facts are the amounts `products` and `categories` tell for the same night.
- False for a missing book or scratch, a night outside 2000-01-01..2099-12-31, a number out of range, or no room.

## Files

| File | Content |
|---|---|
| `mix_views.h` | the scratch (arena, text, arguments, totals, order) and the module |
| `src/mix_views_on.c` | the checks, the argument reader, the dispatch and the reply |
| `src/mix_views_args.c` | the arguments of each tool |
| `src/mix_views_scan.c` | the sums over a range, the product order, the receipt pick and order |
| `src/mix_views_receipts.c`, `src/mix_views_sums.c` | the four answers |
| `src/mix_views_text.c` | shared pieces of text |
| `src/mix_views_glue.c` | the tables, the read and the emit helper |
| `tests/mix_views_bench.*`, `tests/mix_views_fixture.h` | the bench (`mix.sales` and `mix.views`, the book preset) and an invented night |
| `tests/mix_views_receipts_test.c` | the receipts answer by value, filters, offset, pages, lines out of the ring, other tools |
| `tests/mix_views_sums_test.c` | products, categories and hours by value, a category filter, the mismatch line, an empty night |
| `tests/mix_views_args_test.c` | every refusal with its text; 62 nights allowed |
| `mix_views_sheets.h`, `src/mix_views_sheet*.c` | the bar table of one night: the columns, the sums, the rows |
| `tests/mix_views_sheet_test.c`, `tests/mix_views_sheet_fuzz.c` | the bar table by value; the sum rule over wild books |
