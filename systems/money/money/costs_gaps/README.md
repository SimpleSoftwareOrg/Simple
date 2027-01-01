# money.costs_gaps

Pure functions: find what is missing in the costs of one month, and suggest figures where the book already holds a usual number and a rate (or a monthly estimate). No clock, no events, no words.

## Public types

- `costs_gap`:
  - `each_cents`: suggested VAT-included cost of one night (for a `COSTS_GAP_LINE` with `suggested` true), or the VAT-included monthly estimate that counts until the bill arrives (for a `COSTS_GAP_BILL` with `suggested` true); 0 otherwise.
  - `each_number`: suggested people or hours of one night in quarters (the unit of `costs_night_row.number`); 0 otherwise.
  - `nights`: bitmask of missing nights in the month (`bit 0` is the 1st of the month, `input->first`); 0 for a bill.
  - `line[COSTS_GAP_LINES_MAX]`: 1-based line numbers belonging to this gap (`n_lines` used, ascending). If more than 8 crew lines are missing on one night, the first 8 are listed; once filled, the remainder appears on the next call.
  - `since_day`: the day from which the suggestion (or monthly estimate) holds in the book; 0 when `suggested` is false.
  - `kind`: `COSTS_GAP_CREW` (1), `COSTS_GAP_LINE` (2), or `COSTS_GAP_BILL` (3).
  - `suggested`: true when the book supplied a suggestion (or monthly estimate).
  - `key`: NUL-terminated identifier (`crew-DD` with the 1-based first day of the month, `line-N`, or `bill-N`).
- `costs_gaps`: up to `COSTS_GAPS_MAX` (64) gaps ordered by most nights first, then crew by first day, then lines, then bills. Any extra gaps are counted in `left_out`.

## Rules

- Only nights that took place (`n_live != 0`, or no events and sales present) and lie strictly before `tonight` are checked.
- Never reports a gap for what is known, entered, billed, ended, below the result (investments), or comes once.
- `COSTS_GAP_CREW`: all unknown nightly lines with a shift position (`costs_line_has_position`) on a night form one gap. Nights whose live events share the same set of series and the same missing lines merge into one gap (key `crew-DD` from the first night). No suggestion.
- `COSTS_GAP_LINE`: any other unknown nightly line forms one gap across all its missing nights (key `line-N`). A nightly line that comes again and is silently absent in `costs_month` on an earlier night because its first standing rate (with an amount) or positive usual number begins later in the same month (matching that night's weekday and series) is also reported here. Suggested when the book holds both a positive usual number and a rate with an amount (not for `share_of_door`) either later in the same month or standing before the first missing night.
- `COSTS_GAP_BILL`: a monthly line (recurring, not an investment, not ended) whose amount is not known, or (once `tonight` is after the last day of the month) whose rate is an estimate and that has no entry and no bill for the month.
