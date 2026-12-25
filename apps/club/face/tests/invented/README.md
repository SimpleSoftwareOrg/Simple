# apps/club/face/tests/invented

The one invented club that the tests of the pages share: types, people, words and one file for each family.
Every value in it is invented.

## Layout

- `invented.h`: the types, the clock and the functions.
- `invented_people.c`: six people and six more askers for the door tests, their rights (areas of the people catalog), and the names of their tokens in
  the key fixture (`tools/e2e/keys`).
  The removed person shows the same name as the bar person, so that a page which tells people apart by name is noticed.
- `invented_words.c`: short, long (Bulgarian), hostile and empty words; days counted from the day that `lib/view/words` shows
  for a moment (it changes at 07:00).
- `invented_hostile.c`: the twenty-one hostile texts, numbered 1 to 21.
- `invented_calendar.h`, `invented_calendar.c`: calendar fixture states (`invented_family_calendar`).
- `invented_calendar_internal.h`, `invented_calendar_content.c`, `invented_calendar_words.c`: content part (texts, DJs, tickets) and shared fold/text helpers in library `invented_calendar_parts` (not in `FAMILY_SOURCES`).
- `invented_shifts.h`, `invented_shifts.c`: people and roster fixture states (`invented_family_shifts`).
- `invented_families.c`: the list of families, closed by NULL.
- `BUCK`, `FAMILY_SOURCES`: the family files.

`INVENTED_NOW_S` is Friday 15 January 2027, 22:30 venue time (base night `2027-01-15`, day `20833`).

## Calendar and shifts functions

- `invented_calendar_fill(words, calendar, content)`: clears and fills calendar and content for `SHORT`, `LONG`, `HOSTILE`, `EMPTY` or `FULL`.
  `venue_calendar_calendar` is filled through the real folds of `venue_calendar_module`; `venue_calendar_content` fields are written directly to stay
  within the 512-byte stack frame without allocation or static buffers, and `invented_day_test` proves byte-for-byte equality with the real folds for
  `SHORT`, `LONG`, `HOSTILE` and `FULL`. In `LONG`, every free text field fills through `core_buf` up to `capacity - 1` (whole UTF-8, leaving at most
  3 bytes unused against the header limit constant). In `HOSTILE`, the 53 free text fields cycle through all 21 hostile texts.
- `invented_calendar_coming(coming, calendar, content)`: fills exactly `coming` unended events (`0` to `64`, capped by `VENUE_CALENDAR_CONTENT_CAP`).
- `invented_calendar_remove(event, calendar, content)`: removes an event from both states through `CALENDAR_EVENT_REMOVED`; returns `false` if absent.
- `invented_event_id(event, identity)`: builds deterministic 16-byte event identity (`e1000000-0000-0000-0000-<event>`).
- `invented_shifts_people(people)`: folds `invented_people[0..5]` as active persons `1` to `6` through `PEOPLE_ADDED`, folds removed
  `invented_people[7]` as person `7` through `PEOPLE_ADDED`, and marks it removed through `PEOPLE_REMOVED` (`n_people = 7`).
- `invented_shifts_fill(words, roster)`: fills positions, shift rows and marked notes through the real folds of `shifts_module`, sharing
  `invented_calendar_fold_into` from `invented_calendar_parts`.

## Nights

| Night | Date | Event | Time (venue) | Details |
|---|---|---|---|---|
| `base - 1` | 2027-01-14 | 1 (`INVENTED_EVENT_LAST`) | 22:00 to 04:00 | Completed, texts, 2 DJs, 3 tickets |
| `base` | 2027-01-15 | 2 (`INVENTED_EVENT_TONIGHT`) | 22:00 to 04:00 | Published, series 1, both languages, dress code, 2 DJs (16 in `FULL`), 3 tickets (16 in `FULL`, one for two) |
| `base + 1` | 2027-01-16 | 3 (`INVENTED_EVENT_NEXT_SOLD_OUT`) | 20:00 to 23:30 | Published, sold out, social, 1 DJ, 1 ticket |
| `base + 1` | 2027-01-16 | 4 (`INVENTED_EVENT_NEXT_PLAIN`) | 23:00 to 05:00 | Published, party, no content entry |
| `base + 2` | 2027-01-17 | none | - | Empty night |
| `base + 5` | 2027-01-20 | 5 (`INVENTED_EVENT_LATER`) | 01:00 to 06:00 (2027-01-21) | Published, starts after midnight so belongs to `base + 5`, texts, no tickets, no shifts |

In `FULL`, events `6` to `46` fill nights `base + 6` to `base + 46` so `45` events have not ended at `INVENTED_NOW_S`.

## Shifts

Positions: `1` = `Bar` (`7000`), `2` = `Door` (`6000`), `3` = `Manager` (`8500`).

| Event | Position | Slot | Person | Time | Marks |
|---|---|---|---|---|---|
| `LAST` (1) | Bar | 1 | 2 | 21:00 to 05:00 | - |
| `LAST` (1) | Door | 1 | 4 | 22:00 to 04:00 | - |
| `LAST` (1) | Bar | 2 | 7 (removed) | 21:00 to 05:00 | - |
| `TONIGHT` (2) | Bar | 1 | 3 | 21:00 to 05:00 | - |
| `TONIGHT` (2) | Bar | 2 | 2 | 21:00 to 05:00 | pay `43210`, note `MARKED_NOTE_TONIGHT_BAR` |
| `TONIGHT` (2) | Bar | 3 | 0 (open) | 21:00 to 05:00 | - |
| `TONIGHT` (2) | Door | 1 | 4 | 22:00 to 04:00 | note `MARKED_NOTE_TONIGHT_DOOR` |
| `TONIGHT` (2) | Manager | 1 | 5 | 21:30 to 05:30 | - |
| `NEXT_SOLD_OUT` (3) | Bar | 1 | 2 | 19:00 to 23:59 | pay `54321`, note `MARKED_NOTE_NEXT_BAR` |
| `NEXT_PLAIN` (4) | Bar | 2 | 2 | 22:30 to 05:00 | overlaps event 3 |
| `NEXT_PLAIN` (4) | Door | 1 | 4 | 23:00 to 05:00 | - |

In `EMPTY`, positions stay and no shifts are added. In `FULL`, person `2` also works Bar slot `1` on events `5` to `46` (all `45` coming events).

## A new family

1. Write `invented_<name>.c` with one `const invented_family invented_family_<name>`. The names are `calendar`, `shifts`,
   `menu`, `recipes`, `knowhow`, `supply`, `money`, `office`, `guests`, `cases`, `posting`.
2. Add `"invented_<name>.c"` to `FAMILY_SOURCES` in `BUCK`.
3. Add the family to `invented_families[]` in `invented_families.c`.

`invented_names_test` reads `FAMILY_SOURCES` from the build file. It is red for a name that is not allowed, and when the
list does not agree with `invented_families[]`. A file that no list names is not built, and the test cannot see it.
