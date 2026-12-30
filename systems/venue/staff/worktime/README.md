# staff.worktime helper

`worktime` holds the calendar and time rules that pay and the labour findings rest on: the public holidays, the minutes of a
shift, the norm of a period and the reference period of a day. It is pure: no state, no events, no fold, no module rule. A
helper of the `staff` subsystem (ruling BU1), used by `staff.contracts` and, through `contracts.h`, by `labourwatch`,
`view_records`, `view_report` and `ask_labour`.

It came out of `contracts`, which had reached the 2,000-line package limit.

| Function | Returns |
|---|---|
| `worktime_day_ok`, `worktime_month_ok` | whether a day is in the catalog's range; whether it is the first day of a month as well |
| `worktime_public_holiday` | the holidays of КТ art. 154: ten fixed days, Good Friday to Easter Monday (Orthodox), and the working day a fixed holiday on a weekend moves to |
| `worktime_shift_minutes` | the worked, night (22:00 to 06:00 local) and converted minutes of a shift; `false` for a shift of no length, over a day, before 0, or with a break above `STAFF_BREAK_MAX` |
| `worktime_norm_minutes` | the working days of a range inside the contract, without holidays, times its daily minutes |
| `worktime_last_day`, `worktime_summarised_on`, `worktime_period` | the last day of a contract, whether summarised time holds on a day, the reference period of a day (else its week) |

Rules worth knowing:

- Minutes are real minutes: a night over the autumn clock change is an hour longer, over the spring one an hour shorter.
- The break counts only in a shift of more than 360 minutes. Night minutes are never more than the worked ones.
- From 240 night minutes on, every seven give one more converted minute, rounded to the nearest.
- The minutes of a shift do not depend on holidays: a shift worked on a holiday has the minutes of an ordinary one, and nothing
  here or in the callers marks it. Holidays only lower the norm.

| File | Content |
|---|---|
| `worktime.h` | the types, limits and functions |
| `src/worktime_civil.c`, `.h` | the day of a year, month and day of the month, or 0; the calendar is `lib/fmt/eutime` |
| `src/worktime_holiday.c`, `worktime_minutes.c`, `worktime_period.c` | the holidays; the minutes of a shift; days, norms and periods |
| `tests/worktime_test.c` | the named cases: the holidays of 2026 and 2027, conversion, break, every length up to a day, norms, periods |
| `tests/worktime_table_test.c` | shifts over both clock changes and into and out of holidays, and the norm of months with holidays |
| `tests/worktime_kit.c`, `.h` | days, times and contracts for the tests |
