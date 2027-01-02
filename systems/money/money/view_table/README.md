# money.view_table

The facts of one month's costs as a table for a wide window: nights down, up to 5 nightly cost lines across, and the monthly bills below.
No sentence and no amount as text. Each part has its own `rows_table` (`view_table_nights_table`, `view_table_head_table`,
`view_table_bills_table`, `view_table_sugs_table`), registered as `money.month_table`, `money.month_table_head`, `money.month_table_bills`,
and `money.month_table_sugs` (owners only, using `eutime_night` like `money.month_gaps`).
What each night and bill costs comes from `money.costs_night` and `money.costs_month`; what is missing and suggested comes from
`money.costs_gaps`.

- Part 1 (`VIEW_TABLE_PART_NIGHTS`, `view_table_nights_table`): at most 12 nights at once before `tonight` that took place (`costs_night_took_place`) and are not open days (`costs_night_day_open`); all nights when they fit, by
  day ascending, else nights with a gap first by day ascending and remaining nights after, paginated with `after` and `rows_rest`. Columns:
  `id` (`YYYY-MM-DD`, `ROWS_RANK_ALWAYS`, `ROWS_CLASS_OPEN`), `day`, `name` (live event name or names joined with `", "`, cut cleanly at 128
  bytes with ellipsis), `came_in_cents` (gross cents with VAT when sales are known, left out only when absent), and for columns 1 to 5: `cost_N_cents`
  (left out when unknown), `missing_N`, and `number_N` (`ROWS_COLUMN_NUMBER`, `ROWS_FIELD_NUMBER`, always empty from the server).
- Part 2 (`VIEW_TABLE_PART_HEAD`, `view_table_head_table`): one row for the whole header when at least one column is shown: `id`
  (`YYYY-MM-DD-<16hex>`, `ROWS_CLASS_OPEN`, hashing the month and ordered line numbers, units, and names), `month_day`, `left_out_count`
  (nightly lines beyond 5), `miss_nights` (all nights that miss something, when they are more than one page of 12; else 0), `name_1`..`name_5`, `unit_1`..`unit_5` (`people`, `hours`,
  or `money`, chosen by `view_table_sheet_unit`; `money` whenever a missing gap of the line is not `priced`), `vat_known_1`..`vat_known_5`, `vat_1`..`vat_5` (`ROWS_FIELD_NUMBER`), and `missing_1`..`missing_5`.
- Part 3 (`VIEW_TABLE_PART_BILLS`, `view_table_bills_table`): one row per non-investment monthly line in `costs_month->row`, missing ones
  first then line number ascending: `id` (`bill-N`), `name`, `known`, `cost_cents` (only when known), `each_cents` (estimated bill with VAT,
  matching `gap_question`), `missing`, `estimated`, `vat_known`,
  `amount` (`ROWS_FIELD_MONEY`), and `vat` (`ROWS_FIELD_NUMBER`).
- Part 4 (`VIEW_TABLE_PART_SUGS`, `view_table_sugs_table`): up to 5 rows carrying suggested `COSTS_GAP_LINE` gaps beside the head:
  `id` (`col-N`, `ROWS_CLASS_OPEN`), `name`, `month_day`, `gap`, `each_cents`, `together_cents` (`each_cents * gap->entries`), and `nights_count`.

Columns are ordered with missing lines first (most missing nights first), then remaining lines by total known cost descending, then line
number ascending. A line with something missing is never left out while a complete line is shown. All `id` columns use `ROWS_RANK_ALWAYS`
and `ROWS_CLASS_OPEN` because they carry only a place number or day; every other column stays `ROWS_CLASS_PAY`, and the reads stay owners-only.

Amounts outside `[-9007199254740991, 9007199254740991]` cents are left out and arrive as unknown. Caller supplies `view_table_scratch`
so stack frames stay within 512 bytes. The module reads, handles, and stores nothing.

Every loop is bounded: at most 31 nights, 48 book lines, 64 gaps, 8 lines per gap, and 512 calendar entries.
