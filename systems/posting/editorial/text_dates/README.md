# text_dates

Pure helper that finds the calendar days a post text speaks of, in English or Bulgarian.
It is ask-only: it never changes the text and misses odd forms rather than inventing dates.
No events, no clock, no allocation, no writable static data.

## Public API (`text_dates.h`)

- `text_dates_find(ask, out)`: scans `ask->text` left to right around `ask->near_day`. It writes at
  most 8 distinct days into `out->finds` in text order, sets `out->count`, `out->is_cut` when it left
  out days of the text (a ninth different day, or a row of 5 days), and counts the bytes it looked at in `out->looks`.
- `local_day` is the number of `posting_zone_day_from_civil`.

## Rules

1. Numeric forms: `31.12`, `31.12.`, `31.12.2026`, `31.12.26`, `1.1`, `31/12`, `31/12/2026`.
   Day first. A digit, letter, mark or currency sign directly before, or a digit, letter, `/` or
   `:` with a digit directly after, is refused (`31.12: party` is a date). After a year the letter `г` may stand (`2026г.`).
   With `/` and without a year the month has two digits, so `24/7` and `1/2` are no dates.
2. Word forms: `31 December`, `31 December 2026`, `31st December`, `31st of December`,
   `December 31`, `December 31st, 2026`, `31 Dec`, `31 Dec.`, `31 декември`, `31-ви декември`,
   `1-ви`, `2-ри`, `3-ти`, `20-ти`, `8-ми`, `1ви`, `31 дек.`. Case does not matter. The month table holds
   all twelve months of both languages, the English three-letter short forms and `Sept`, and the
   Bulgarian short forms with their full stop. A month name alone is never a date.
3. A row of up to 4 written day numbers before one month (`30 and 31 December`, `30, 31 December`,
   `30-31 December`, `30–31 December`, `30 и 31 декември`, `28.12 - 31.12`) gives one find per
   written number; the days between are not added. A row of 5 numbers before a month gives no find and sets `is_cut`.
4. Without a year the nearest year to `near_day` is chosen, the later year on a tie. A written
   2-digit year means `2000 + value` and counts in numeric forms only (`31 December 22:00` is a time); a 4-digit year must be 1970 to 2199. Dates outside that
   range are no date. A year-less `29.02` counts only leap years.
5. A day that does not exist is no date: `31.11`, `30 February`, `29.02` in a common year.
6. Times (`22.30`, `10.11 h`, `10.11 ч.`, `от 10.11 часа`), prices (`€12.10`, `12.10 лв.`,
   `12.10 EUR`, `12.10%`), versions and addresses (`1.2.3`, `10.0.0.1`), links from `http`,
   `www.` or `t.me/` to the next space, and phone-like groups are refused. A plain `10.11` is a
   date.
7. A repeated day is one find, the first written. More than 8 different days sets `is_cut`.
8. `offset` and `length` cover the words as written, including a written year; in a shared-month
   row only the last day carries the month and year, earlier hits carry just their day token.
9. Any bytes are accepted: empty, NULL with length 0, NUL bytes, broken or truncated UTF-8.
   Scanning continues past them and stays linear.

## Search bounds

Every loop inside a loop is bounded by a small constant or by a remembered end:

- The main scan visits each byte once; a found date, row or link advances past its whole span.
- A link scan runs from `http`, `www.` or `t.me/` to the next byte at or below space; it never
  restarts inside the skipped span.
- A digit run reads at most 2 digits for day or month and at most 4 for a year; one more digit is
  refused by a single peek.
- A day row reads at most 4 day tokens plus one token only to detect and refuse a 5th; its inner
  separator and month attempts each read a bounded word or 4 digits.
- Month matching compares only table rows with the same folded first code point; the table is a
  fixed 45 rows and each name is at most 9 code points.
- Nearest-year search checks at most 3 years, or 17 years for `29.02`.
- `looks` is the count of bytes read through the byte decoder; the hostile tests pin it at no more
  than `32 * length + 256`, including 8,192 bytes of `1.`, `31 `, `д` and `1,`.
