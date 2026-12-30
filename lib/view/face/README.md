# face: what a page shows of the things of an application

Pure. No clock, no files, no state of its own.

## Words for numbers (`face_words.h`)

The one writer of amounts, days and times for pages. A view hands over raw numbers (kinds 5 to 9 of `lib/view/rows`), and `face_words_told` stands
as `told` in `rows_words`, so that no view writes its own.

| Function | Takes | Writes |
|---|---|---|
| `face_words_number` | a whole number | `4,310`, `−12` |
| `face_words_decimal` | a number in units of its last decimal, at most 3 of them | `1,234.5` |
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
`given` takes the value of an argument from a setting of the block or a value of the page, by its name, or a value that is always the same (`fixed`), one of the two. Only a joined block has it: the document of any
other block names its arguments itself. An argument stands once in `given` and `from` together.
`extra`: whoever may not read it gets the block without it. Never the first source, and no `from` names it (`FACE_SOURCE_BROKEN`).

**Columns that leave the server.** A page's data hold the columns its document shows and those named in `also`, for a link or a button of the row; the
rest is dropped by `lib/view/pagelook`. A name of `also` is a column of the row, or `list/column` for a list inside it. A wrong name stops the build
(`FACE_SOURCE_COLUMN`).

## Words of states

`face_states` is one table for all pages: the word of the cell, what is shown (at most 40 bytes) and one of five tones: normal 1, needed 2, broken 3,
proved 4, on its way 5. A word stands once, and the same shown words never have two tones. The table itself comes with the blocks.

## What a page may do: the row of an action (`face_deed.h`, target `deed`)

An application has one `face_deed` for each action that changes something: the verb on its button, how dangerous it is, what a second press
would do, which read shows the state before, and the fields of its form (`face_field`). `face_deeds_check` judges all rows at once
against `face_deed_facts` (the declared actions, what they take, the looks, the tried examples, the places of buttons) and gives the first
fault with its action, its code and a sentence. The rows and the facts are the caller's; this module names no action.

| Code | Refused |
|---|---|
| `NO_ROW`, `TWO_ROWS`, `NOT_A_CHANGE` | an action that changes something without a row or with two; a row for anything else |
| `NEVER_WITHOUT_REASON`, `NOT_SAID_HOW_TO_ASK` | danger 4 (`FACE_NOT_OFFERED`) without its reason; no button and no sentence how to ask |
| `OPEN_WITHOUT_REASON` | an open refusal without a reason: what a refusal said is not kept, unless `refusal_open_reason` says why it may be |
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
