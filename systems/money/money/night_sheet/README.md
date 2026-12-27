# money.money night_sheet

The money of one night as two tables of rows for a page. Pure: no state, no handler, no event.

| Read | Table | Class of the columns | Needs |
|---|---|---|---|
| `night_sheet_income_collect` | `night_sheet_income_table` | money | the sales and bank states |
| `night_sheet_shifts_collect` | `night_sheet_shifts_table` | pay (the row's id is open) | the sales and venue states |

A collect is false when a state it needs is missing, the night is outside 10957 to 47481, or the answer does not fit.
The shifts are walked as `books/monthcheck` walks them: the same span of the night, at most 4 events and 12 shifts of each, and only a
shift with a person counts. A pay below nought is not known. Sums saturate.
