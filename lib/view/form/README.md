# form: read what a person typed

The pure readers of the form fields. Each gives either the exact value or one plain sentence that says what to change.
No clock, no file, no state, no allocation. Nothing here is linked into the server yet.

## Contract

Every reader answers `FORM_READ` (the value is set), `FORM_EMPTY` (nothing typed and not required, the value is untouched)
or `FORM_FAULT` (`said` holds the sentence, the value is untouched). Empty is never zero.

- Text that is not valid UTF-8 is refused by every reader that takes free text.
- Spaces at both ends fall away, also the hard, thin and narrow spaces. A control sign between words becomes one space. Control signs at the ends and signs that show as
  nothing fall away (`json_utf8_hidden`), except the two that emoji are built with where an emoji has them.

| Reader | Accepts | Value |
|---|---|---|
| `form_read_money` | `45`, `45,5`, `45.50`, `45,50 €`, `45.50 EUR`, `1 250`, `1.250,00`, `1,250.00`, a leading `-` | cents |
| `form_read_decimal` | as money without a currency; 2 places, or 3 where the row says so | thousandths |
| `form_read_number` | digits, a leading `-`, at most 18 digits | the number |
| `form_read_day` | `2026-12-31`, `31.12.2026`, `1.2.26`, years 2000 to 2099 (two digits: 00 to 79) | days since 1970-01-01 |
| `form_read_clock` | `22:00`, `9:30`, `22.00`, `2200` | minutes of the day |
| `form_read_moment` | a day, spaces, a clock, in the place given by its standard offset (EU summer time) | UTC seconds |
| `form_read_words` | one line, or lines kept (`lines_kept`); at most `byte_limit` bytes | clean text in the caller's buffer |
| `form_read_choice`, `form_read_choices` | exactly the values the row sends, at most 16 | an index, or a bit mask |
| `form_read_yes` | `true`, `false` | yes or no |

`form_money_show` writes `1,250.00 €`, the form shown on a question.
Limits in sentences are written as a person types them, with a comma and no sign for thousands: `At most 1000,00 €.`, `At least 0,5.`.

## Rules that decide

- One `.` or `,` before exactly three digits is always refused (it means 1250 to one person and 1.25 to another).
  With two different signs, the first part thousands and the last one the cents. Thousands never start with zero.
- At most 12 whole digits. More is outside the row's limits.
- A wall time that the spring change skips is refused. A wall time that comes twice in autumn is read as the first one,
  and `said` holds a sentence to show, with `FORM_READ`.
- A text over its limit is told in letters: the bytes over, halved and rounded up when the text has Cyrillic.

## Not here

A picker's id is looked up in the picker's read, so it is not a reader of typed text.

## Tests

`tests/form_money_cases.h` is the one table of amounts for all users of money fields (`//lib/view/form:money_cases`).
`form_read_test` (money, numbers, decimals), `form_day_test` (days, clocks, moments), `form_words_test` (words, choices,
yes) and `form_read_fuzz`.
