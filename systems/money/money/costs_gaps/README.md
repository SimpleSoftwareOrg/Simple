# money.costs_gaps

Pure functions: find what is missing in the costs of one month, and suggest figures where the book already holds a usual number and a rate (or a monthly estimate). No clock, no events, no words.

## Public types

- `costs_gap`:
  - `each_cents`: suggested VAT-included cost of one night (for a `COSTS_GAP_LINE` with `suggested` true), or the VAT-included monthly estimate that counts until the bill arrives (for a `COSTS_GAP_BILL` with `suggested` true); 0 otherwise.
  - `each_number`: suggested people or hours of one night in quarters (the unit of `costs_night_row.number`); 0 otherwise.
  - `nights`: bitmask of missing nights in the month (`bit 0` is the 1st of the month, `input->first`); 0 for a bill.
  - `entries`: number of entries that will be written for this gap (counting unfilled live events per night for `per_person_event`; 1 for a bill).
  - `line[COSTS_GAP_LINES_MAX]`: 1-based line numbers belonging to this gap (`n_lines` used, ascending). If more than 8 crew lines are missing on one night, the first 8 are listed; once filled, the remainder appears on the next call.
  - `since_day`: the day from which the suggestion (or monthly estimate) holds in the book; 0 when `suggested` is false.
  - `kind`: `COSTS_GAP_CREW` (1), `COSTS_GAP_LINE` (2), `COSTS_GAP_BILL` (3), or `COSTS_GAP_NIGHT` (4).
  - `suggested`: true when the book supplied a suggestion (or monthly estimate).
  - `vat_known`: true when the standing or nearest later fit has one VAT (even with two ways of paying, leaving paid unsaid), or without a fit when all rates of the line that were not ended (including by a standing `none_days` = all rate) agree on one VAT.
  - `priced`: true when `costs_gaps_priced` holds for the gap's nights (counted by people or hours, fit has a rate, and none of `two_amount`, `two_vat`, `two_paid`).
  - `key`: NUL-terminated identifier (`crew-DD` with the 1-based first day of the month, `line-N` or `line-N-DD`, `bill-N`, or `night-DD`).
- `costs_gaps`: up to `COSTS_GAPS_MAX` (64) gaps. `costs_gaps_find` orders by most nights first, then crew by first day, then lines (by line, then first day), then bills. `costs_gaps_find_nights` emits one `COSTS_GAP_NIGHT` per night with missing lines, oldest night first, then the monthly bills. Any extra gaps are counted in `left_out`.

## Rules

- Only nights that took place (`costs_night_took_place`) and are not open days (`costs_night_day_open`), lying strictly before `tonight`, are checked.
- Never reports a gap for what is known, entered, billed, ended, below the result (investments), or comes once.
- Every question groups only nights whose full fit is equal (rate in cents, VAT, paid, usual number, whether there is a fit, and the day it is from) and splits them into parts taking the earliest nights so that written entries (`per_person_event` counts unfilled live events on each night, at least 1) stay within `COSTS_GAPS_SAVE_MAX` (24).
- Ended or replaced rates and usual numbers from before a night are never searched backwards or suggested; only standing or nearest later fits apply.
- `COSTS_GAP_CREW`: all unknown nightly lines with a shift position (`costs_line_has_position`) where `costs_gaps_priced` holds (never `share_of_door`, unpriced lines, or lines with conflicting rates) form one gap on a night. Nights whose live events share the same set of series, the same missing lines, and the same full fit merge into one gap, split into parts of at most 24 entries (key `crew-DD` from each part's first night). No suggestion.
- `COSTS_GAP_LINE`: any other unknown nightly line (including unpriced lines with a position) forms one or more gaps of at most 24 entries, grouped by full fit. For `per_person_event` nights with several live events, every live event's own fit is evaluated and differing fits clear the suggestion. Standing rate merges mark `two_paid` and clear `amount`, `vat`, and `paid` whenever an event has a non-amount rate beside an amount rate so event order never changes the fit. The first part uses key `line-N` unless earlier days of the month already have entries or bills for the line; later parts (and the remaining part after the first is answered) use `line-N-DD` with the part's 1-based first night. A nightly line that comes again and is silently absent in `costs_month` on an earlier night because its first standing rate (with an amount) or positive usual number begins later in the same month (matching that night's weekday and series) is also reported here. Suggested per part when the book holds both a positive usual number and a rate with an amount (not for `share_of_door`) either standing on or nearest later in the same month.
- `COSTS_GAP_BILL`: a monthly line (recurring, not an investment, not ended) whose amount is not known (a later month's rate, entry, or bill does not hide an earlier missing month), or (once `tonight` is after the last day of the month) whose rate is an estimate and that has no entry and no bill for the month.
- `COSTS_GAP_NIGHT`: emitted by `costs_gaps_find_nights`, sharing `costs_gaps_scan_day` with `costs_gaps_find`. One gap per night (`night-DD`, one bit in `nights`), listing missing crew lines ascending followed by other missing lines ascending, stopped at `COSTS_GAP_LINES_MAX` (8) lines or `COSTS_GAPS_SAVE_MAX` (24) entries (always admitting at least the first line). Remaining lines appear under the same `night-DD` key after the first answer.
- `costs_gaps_suggest`: returns the fitting suggestion (`known`, `number` in quarters, `cents`, `since_day`) for one line and one day, shared with `COSTS_GAP_LINE`.
