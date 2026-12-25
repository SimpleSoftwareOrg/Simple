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

## What a page may do: the row of an action (`face_deed.h`, target `deed`)

An application has one `face_deed` for each action that changes something: the verb on its button, how dangerous it is, what a second press
would do, which read shows the state before, and the fields of its form (`face_field`). `face_deeds_check` judges all rows at once
against `face_deed_facts` (the declared actions, what they take, the looks, the tried examples, the places of buttons) and gives the first
fault with its action, its code and a sentence. The rows and the facts are the caller's; this module names no action.

| Code | Refused |
|---|---|
| `NO_ROW`, `TWO_ROWS`, `NOT_A_CHANGE` | an action that changes something without a row or with two; a row for anything else |
| `NEVER_WITHOUT_REASON`, `NOT_SAID_HOW_TO_ASK` | danger 4 (`FACE_NEVER`) without its reason; no button and no sentence how to ask |
| `LOOK_CHANGES` | a look at an action that changes something |
| `OLD_VALUE_UNSEEN` | a field that clears what is left out, without the column of its old value |
| `BOOKS_WITHOUT_NUMBER`, `BOOKS_UNASKED` | what books twice without a form number, or without a question |
| `NO_WARNING`, `TYPED_WRONG` | danger 3, also by a `raise`, without a warning or without a word to type; such a word below danger 3 |
| `SCHEMA_DIFFERS` | a served row: a field the action does not take, wider limits, another choice, a required argument that nobody gives |
| `ID_NOT_SENT`, `FIXED_WITHOUT_COLUMN` | an exact id that must go along and does not; an id without the column it comes from |
| `TOO_MANY_FIELDS` | more than 14 fields on one part of the form at one time, counted by the `when` of each field |
| `RAISE_WRONG` | danger falls only to 1 and only by the value `false`; `value` NULL is any value, `""` is an argument left out |
| `WORD_NOT_FOR_PEOPLE` | agent, tool, argument, MCP, screen, panel, widget, layout, dashboard, default in words for people |
| `MONEY_WITHOUT_UNIT`, `TEXT_WRONG` | money without cents or euro; `text_of` anywhere but at a long text with an old value |
| `UNDO_NOT_SERVED`, `NO_STATE_BEFORE` | a way back that is not served; no read of the state before while a repeat would pass |
| `NOT_TRIED`, `NO_PLACE` | a served row without a tried example or without a place for its button |
| `BAD_ROW`, `BAD_FIELD` | a verb over 24 letters, a hint over 80, more than 64 fields, 16 choices or 2 parts, an argument in two fields, unknown values |

`face_deed_test` has one broken row for each code and the sound example.
