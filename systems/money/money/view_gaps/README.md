# money.view_gaps

The facts of what is missing in one month's costs, for the card on the month page and the page that asks one question at a time. No sentence
and no amount as text: those stand in `apps/club/face/blocks/month_missing.json` and `gap_question.json`. What is missing and what is
suggested come from `money.costs_gaps`; nothing here decides a gap or a figure.

Part 1 (`VIEW_GAPS_PART_QUESTIONS`) emits one row per question (or one row after `after` when `limit` is set, with `rows_rest` for the rest).
Part 2 (`VIEW_GAPS_PART_SUM`) emits one row with `missing_count`, `to_gaps`, and the first three questions in `first`, or no row at all when
nothing is missing.

What is not known is left out and arrives as not known, never as 0 (also amounts and hundredths beyond 9007199254740991). Quarter-units of
`costs_gap.each_number` are scaled by 25 to hundredths for `hours` and `people`. Crew labels `label_1` to `label_8` come from the book when
present and in range.

It is a module only so that the border check lets the page read it; it reads, handles and stores nothing.

Every search is bounded: at most 64 gaps, 31 nights per month, 8 crew lines per gap, 48 book lines, and 512 calendar entries once per row.
