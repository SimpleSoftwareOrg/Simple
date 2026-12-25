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
