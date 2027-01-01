# money.costs_fill

Pure functions for the tools `fill_costs` and `answer_cost_gap`: fill missing costs of a month (1 to 64 rows per call) or answer one gap reported by `money.costs_gaps`, sharing event, rate, holder, and refusal helpers from `money.costs_enter`. No clock, no events emitted directly.

- Both tools run in two steps: without `confirm` they return a look summary naming `seen` (`book->last_fact + costs_entry_last(book)`); with `confirm: true` and that `seen`, they emit one `money.costs_entry_set` per changed row. Any change stored in the costs meanwhile refuses the confirmation.
- `fill_costs`: `month` (`YYYY-MM`), `costs` (1 to 64 rows of `line`, optional `date` left out for monthly lines, and either `amount` or `number`), optional `reason`, `confirm`, `seen`. If `number` is given on a day without a rate, the nearest standing rate of that line is used and named in the look. VAT and `paid` come from the rate used or an existing entry there; if neither exists, VAT is 0 only when every standing rate of that line says 0, otherwise the row is refused.
- `answer_cost_gap`: `month`, `gap` (key from `costs_gaps`), and exactly one of `usual: true`, `number`, `amount`, or `people_1`..`people_8` (0 to 9; omitted lines count as 0 people and are entered as 0.00). A key that is no longer a gap answers "This is filled in already."
- All rows are validated (including duplicates, dates outside the month, multiple fitting events, VAT, book capacity, and `costs_entry_refused`) before anything is emitted. Unchanged rows write nothing.
