# money.view_table

The facts of one month's costs as a table for a wide window: nights down, up to 10 nightly cost lines across, and the monthly bills below.
No sentence and no amount as text. The read is designed as `money.month_table` with arguments `month` and `part` (not registered here).
What each night and bill costs comes from `money.costs_night` and `money.costs_month`; what is missing and suggested comes from
`money.costs_gaps`.

- Part 1 (`VIEW_TABLE_PART_NIGHTS`): one row per night that took place before `tonight`, oldest first (at most 31). Columns: `id`
  (`YYYY-MM-DD`), `day`, `name` (live event name or names joined with `", "`, cut cleanly at 128 bytes with ellipsis), `came_in_cents`
  (net cents when sales and VAT are known, left out otherwise), and for columns 1 to 10: `known_N`, `cost_N_cents` (only when known),
  `missing_N` (`money.costs_gaps` names this night and line), and `number_N` (`ROWS_FIELD_WORDS`, 16 bytes, always empty from the server).
  When a line does not exist for a night and is not missing there, both switches are false and `cost_N_cents` is left out.
- Part 2 (`VIEW_TABLE_PART_HEAD`): one row per shown column (up to 10): `id` (`col-N`), `place` (1 to 10), `name`, `unit` (`people`,
  `hours`, or `money`; `money` whenever any missing gap for the column is not `priced`), `missing_count`, `left_out_count` (nightly lines beyond 10), `vat_known`, and when `money.costs_gaps` has a suggested
  `COSTS_GAP_LINE` gap for the line: `gap`, `each_cents`, `together_cents` (multiplying `each_cents` by `gap->entries` when non-zero, counting entries rather than nights), and `nights_count` (the nights of that suggested gap part).
- Part 3 (`VIEW_TABLE_PART_BILLS`): one row per non-investment monthly line in `costs_month->row`: `id` (`bill-N`), `name`, `known`,
  `cost_cents` (only when known), `missing` (`COSTS_GAP_BILL` in `money.costs_gaps`), `estimated`, `vat_known`, and `amount` (`ROWS_FIELD_MONEY`,
  always empty from the server).

Columns are ordered with missing lines first (most missing nights first), then remaining lines by total known cost descending, then line
number ascending. A line with something missing is never left out while a complete line is shown.

Amounts outside `[-9007199254740991, 9007199254740991]` cents are left out and arrive as unknown. Caller supplies `view_table_scratch`
so stack frames stay within 512 bytes. The module reads, handles, and stores nothing.

Every loop is bounded: at most 31 nights, 48 book lines, 64 gaps, 8 lines per gap, and 512 calendar entries.
