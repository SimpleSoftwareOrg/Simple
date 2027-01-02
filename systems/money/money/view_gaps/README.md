# money.view_gaps

The facts of what is missing in one month's costs, for the card on the month page and the page that asks one question at a time. No sentence
and no amount as text: those stand in `apps/club/face/blocks/month_missing.json` and `gap_question.json`. What is missing and what is
suggested come from `money.costs_gaps`; nothing here decides a gap or a figure.

Part 1 (`VIEW_GAPS_PART_QUESTIONS`) emits one row per question (or one row after `after` when `limit` is set, with `rows_rest` counting remaining reachable questions without `left_out`),
carrying `month_day`, `of_count` (including `left_out`), `to_month`, `to_gaps` on the last row when more than one question is missing, `vat_known`, `per` (`night` or `event`, omitted for bills and `done`), `entries_count` (omitted for bills and `done`), `income_cents` (for a `night` gap when known), and the `fields` list (up to 8 rows: `id` 1..8,
`label`, `unit` of `people`, `hours` or `money`, `asks_vat`, editable columns `number`, `amount` and `vat`, a picked 0, 9 or 20, and `hint`). For a `night` question (`kind = "night"`), `name` holds the event name (two events: both joined by ", "; more: first and "and N more"; none: omitted), `first_day` holds the night, each field carries the fitting starting value from `costs_gaps_suggest` (`amount` in cents for money, whole `number` for people or hours; fractional quarter-hours stay empty in `number` because `ROWS_COLUMN_NUMBER` holds integers only and appear in `hint` with the unit), and `hint` says "as on" the day when known. After the last question, or after one that is answered by now, the first
question comes again, so the skipped ones are never lost. When nothing is missing and no open days remain it emits one `kind = "done"` row with `month_day` and `to_month`; when only open days remain (`read->open->count > 0`) it emits no row so the block shows its calm line. `view_gaps_sheet_has` still returns `false` when nothing is missing.
Part 2 (`VIEW_GAPS_PART_SUM`) emits one row with `missing_count` (including `left_out` and `read->open->count`), `to_gaps`, and the first three questions in `first` (open days first with `"No event"`, `nights_count` 1 and `first_day`; then gaps, with `first_day` for `night` gaps), or no row at all when nothing is missing and no open days remain.

`together_cents` multiplies `each_cents` by `gap->entries` when non-zero (counting entries to be written, not nights). An unpriced line gap (`!gap->priced`) emits `unit` as `none` and its field `unit` as `money`, with `asks_vat` set when VAT is unknown. An event name of 56 bytes is emitted in full without cutting or appending an ellipsis. What is not known is left out and arrives as not known, never as 0 (also amounts and hundredths beyond 9007199254740991). Quarter-units of
`costs_gap.each_number` are scaled by 25 to hundredths for `hours` and `people`. Field labels come from the book when present and in range.

It is a module only so that the border check lets the page read it; it reads, handles and stores nothing.

Every search is bounded: at most 64 gaps, 31 nights per month, 8 crew lines per gap, 48 book lines, and 512 calendar entries once per row.
