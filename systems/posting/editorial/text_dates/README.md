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
   Directly after a date, a `-`, `/` or dash joins the next one: `28.12-31.12`, `28.12/31.12`, `31.12-1 January`, `December 31-January 1`.
   After `/` a whole date must follow (`31.12/22` is refused). A mark before the first date still refuses it.
2. Word forms: `31 December`, `31 December 2026`, `31st December`, `31st of December`,
   `December 31`, `December 31st, 2026`, `31 Dec`, `31 Dec.`, `31 декември`, `31-ви декември`,
   `1-ви`, `2-ри`, `3-ти`, `20-ти`, `8-ми`, `1ви`, `31 дек.`. Case does not matter. The month table holds
   all twelve months of both languages, the English three-letter short forms and `Sept`, and the
   Bulgarian short forms with their full stop, the German names and `Okt`, `Dez`. A month name alone is never a date.
   A full stop after the day (`31. Dezember`) needs a name that German uses, so `10. May` and `31. декември` are no dates.
3. A row of up to 4 written day numbers before one month (`30 and 31 December`, `30, 31 December`,
   `30-31 December`, `30–31 December`, `30 и 31 декември`, `28.12 - 31.12`) gives one find per
   written number; the days between are not added. Between them stand `,`, `-`, a dash, `&`, `and`, `to`, `и`, `до`, `und`, `bis`.
   Two rising days before one month may have a `/`: `30/31 December`. Two joined days before a numeric month: `30-31.12`, `30/31.12`,
   `09./10.01.`, `30.-31.12.`; without the full stop the month has two digits, and in `31.-2.1.` only the 2nd is read.
   After the month: `January 9 and 10`, with a year behind the last for all; the later day is larger, and behind it stands the end of the line, a year or
   a mark, never a letter, a number, `+`, `%` or a currency: `January 9 - 21+`, `January 9 - 20 euros` and `January 9 and 10 at the bar` give the 9th. A row of 5 numbers before a month gives no find and sets `is_cut`.
4. Without a year the nearest year to `near_day` is chosen, the later year on a tie. A written
   2-digit year means `2000 + value` and counts in numeric forms only (`31 December 22:00` is a time); a 4-digit year must be 1970 to 2199. Dates outside that
   range are no date. A year-less `29.02` counts only leap years.
5. A day that does not exist is no date: `31.11`, `30 February`, `29.02` in a common year.
6. Times (`22.30`, `10.11 h`, `10.11 ч.`, `от 10.11 часа`), prices (`€12.10`, `12.10 лв.`,
   `12.10 EUR`, `12.10%`), amounts (`1.5 l`, `2.5 литра`, `1.5 percent`, `1.5 kg`), hours (`20-22.10 Uhr`, `10.11 o'clock`), `20.10+`, versions and addresses (`1.2.3`, `10.0.0.1`), links from `http`,
   `www.` or `t.me/` to the next space, and phone-like groups are refused. A plain `10.11` is a
   date. `am` and `pm` refuse a numeric date up to the 12th without a year or a last full stop (`10.11 pm`, but `31.12 am See`).
   `5 may enter` is no date: `may` in small letters before a verb of the list, without `on` before the day. `май` before a verb counts as
   "maybe" only behind a counting word (`маса 5 май е свободна`); `5 май ще има` stays a date, since a date too many only asks.
   When the second of two joined dates is such a time or amount, the first is none either (`10.10-12.10 lv`). `N/10` up to `10/10` is a mark
   out of ten. `10/11/12` and `02/10.11.12` are numbers, no days. Behind a number that starts with `0` or `+` (`088 12.12.12`, `+359 88 10/11.12`)
   a numeric date is part of a phone number, but not behind an hour (`22:00 31.12`).
   Taken for a date although it may be none, because nothing tells them apart: `10.10-11.10` as hours, `1-10.10` as a scale.
   Not read: more than one later day after a month (`January 1 and 2 and 3`: only the 1st), a later day before a word, `10/10` as the 10th of October,
   `2026-12-31`, `30 and 31.12` (only the 31st), rows of three joined days (`28./29./30.12`), `31.Dezember` without a space.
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
  fixed 55 rows and each name is at most 9 code points.
- A joined date is allowed at one remembered place (`joined_at`), so no scan goes back. After `/` one more date is read ahead.
- An amount, a time or a verb is looked up in fixed lists of at most 30 words, and only at a letter; a counting word in 7.
- A phone number is looked for in the 16 bytes before a numeric date. After a numeric date one joined date is read ahead.
- Nearest-year search checks at most 3 years, or 17 years for `29.02`.
- `looks` is the count of bytes read through the byte decoder; the hostile tests pin it at no more
  than `32 * length + 256`, including 8,192 bytes of `1.`, `31 `, `д` and `1,`.
