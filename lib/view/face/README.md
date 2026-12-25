# face: what a page shows of the things of an application

Pure. No clock, no files, no state of its own.

## Words for numbers (`face_words.h`)

The one writer of amounts, days and times for pages. A view hands over raw numbers (kinds 5 to 9 of `lib/view/rows`), and `face_words_told` stands
as `told` in `rows_words`, so that no view writes its own.

| Function | Takes | Writes |
|---|---|---|
| `face_words_number` | a whole number | `4,310`, `−12` |
| `face_words_money` | cents | `4,310.50 €`, `−12.00 €`, `0.05 €`: comma, point, always two digits, a space that does not break before the sign |
| `face_words_day` | day number since 1970 | `Sat 26 Dec`; with the year only when it is not the year of `today`: `Fri 1 Jan 2027` |
| `face_words_clock` | minutes after local midnight | `22:00` |
| `face_words_moment` | seconds since 1970 in UTC | `Sat 26 Dec, 22:00` in local time, summer time as in `lib/fmt/eutime` |

- The minus is the real minus sign (U+2212), not a hyphen. The words of a day come from `lib/view/words`.
- Nothing is written relative to now ("tomorrow"): a page would change by itself and a press would find another state than the one shown.
- `face_words` holds `today` (a day number), the club's offset without summer time and the bytes of the answer. An answer is good until the next call.
- Refused with no words (`rows` then writes its mark): a day before 1970 or after 2199, a clock outside 0 to 1439, a moment outside the same
  years, a kind that is no number, no place.
- The longest answer has 33 bytes, the smallest number of cents; there is room for 39.

## Rows of looks (`face.h`)

A **look** is a read that a page may ask. The application has one row for each read; `face_book_check` joins the rows with the declared actions and
stops the build with a fault and the name it stands for.

| Member | Is |
|---|---|
| `read` | `family.read` |
| `thing` | the columns (`rows_table`); every column tells label, rank and class. NULL only with `text_safe`: then the read is shown as text |
| `way` | `FACE_COLLECT` 1 or `FACE_CHAIN` 2; a chain has `first_module`, `start` (`FACE_ASKED` 0, `FACE_REQUEST` 1) and the event kinds to `follow` and to `drop` |
| `class` | the trace: quiet 1 (nothing stored), noted 2 (counted without names), stored 3 (with its audit row), never 4 |
| `reason` | for never: why, at most 120 bytes, for people. For the others NULL |
| `arguments` | number, night, range, month, choice, pick, words, place, with the numbers 0 to 7 of `screendoc`'s kinds of arguments |
| `text_safe` | the text of the read may be shown; first value no |

| Rule | Fault |
|---|---|
| every declared action has exactly one row, a look or a deed | `FACE_ACTION_FORGOTTEN`, `FACE_ACTION_TWICE` |
| never has a reason | `FACE_LOOK_REASON` |
| a look names only an action that is marked read-only, a deed only another one | `FACE_LOOK_CHANGES`, `FACE_DEED_LOOKS` |
| a row names a declared action | `FACE_LOOK_UNKNOWN`, `FACE_DEED_UNKNOWN` |
| arguments, choices, limits and what is required agree with the action's schema | `FACE_ARGUMENT_STRANGE`, `_MISSING`, `_DIFFERS` |

`maxLength`, `minimum`, `maximum` are compared when the schema has them. A boolean of the schema is a choice of `true` and `false`.

## Sources of a block

A `face_source` is one read of a block, at most three in a block. `from` takes the value of an argument from the first row of an **earlier** source: its own
or a later one is refused (`FACE_SOURCE_LATER`). `only` keeps the one row whose `id` stands in the address, so the thing must have an `id`. Both
stand here and not on the look, because one read serves several blocks and has one row.

**Columns that leave the server.** A page's data hold the columns its document shows and those named in `also`, for a link or a button of the row; the
rest is dropped by `lib/view/pagelook`. A name of `also` is a column of the row, or `list/column` for a list inside it. A wrong name stops the build
(`FACE_SOURCE_COLUMN`).

## Words of states

`face_states` is one table for all pages: the word of the cell, what is shown (at most 40 bytes) and one of five tones: normal 1, needed 2, broken 3,
proved 4, on its way 5. A word stands once, and the same shown words never have two tones. The table itself comes with the blocks.
