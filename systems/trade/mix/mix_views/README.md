# mix.views

The module of `trade.mix` that answers the four sales tools (feature plan R-5, F514). It reads `mix.book` (`mix.sales`)
and keeps no state. `mix.status` answers `get_sales_status` and `mix.backfill` answers `backfill_sales_lines` (F515); each leaves these four alone, and
`mix.views` leaves theirs alone.

| Tool | Arguments | Answer |
|---|---|---|
| `list_sales_receipts` | `date` (required), `register` (`door`, `bar`, `other`), `hour` 0..23, `offset` 0..16,384 | the night's receipts by completion time (then by number): time, till, number, total, payment split and tip from Money, refund and status, then each line: quantity, product, category (or "tip"), unit price, line total |
| `list_sales_products` | `date`, or `from` and `to` (at most 62 nights); `category` (a category name) | per product, by revenue: quantity, revenue, share of the total; the header gives the total and the bar income |
| `list_sales_categories` | `date`, or `from` and `to` | per category (and "no category"): quantity, revenue, share of the total; comps at the door; tips |
| `list_sales_hours` | `date` (required) | per hour from noon to noon, the total and each category's quantity and revenue |

## Rules

- A night is `eutime_night` with base offset 7,200 (Money's nights). Dates are YYYY-MM-DD, nights 2000-01-01..2099-12-31.
- The sums count receipt rows with lines and status normal; deleted, open, temporary and other receipts are listed by
  `list_sales_receipts` but not summed. Tip lines are summed apart, as tips.
- Bar income is the sum of the bar till's line totals (tips left out). When the bar receipts that have both lines and
  Money's payment disagree (all their lines, tips included, against cash + card + other), the products view adds a
  mismatch line. F517 checks this against a real night.
- Comps are door-till lines of 0 cents, counted by quantity.
- A receipt whose lines have left the line ring is said ("lines no longer kept") and left out of the sums, with a count.
- Shares are hundredths of a percent, rounded down. A quantity that is whole shows as a whole number, else with two places.
- A receipts answer stops before it passes 24,000 characters and says the offset to continue with.
- The plan's "share of bar income" per product is a share of the total instead: door products have no bar income.
  `event_id` for receipts waits for the calendar link.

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
