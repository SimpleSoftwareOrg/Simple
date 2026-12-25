# lib/ds/moveover

Whether one part of a way of working may move from an old way to a new one, and who writes in the meantime. The state of
one repository is a fold over facts. Pure, no clock; it compares nothing and switches nothing. The caller owns the state
(96 bytes); all zero is the beginning: nothing was compared and the old way writes everywhere.

The parts, in the order in which they move: runs and reviews, tickets, landing order, home of the code.

`moveover_apply` enters one fact. A refused fact changes no byte. An unknown kind or part is refused first.

| Fact | Fields | Effect | Refused, in this order |
|---|---|---|---|
| `DAY` | part, day, compared, differed, explained | the figures of this part for this day | a day of 0 or above 65535; more differed than compared or more explained than differed; this day was told already; the day is before the newest one of this part |
| `MOVED` | part, day (today) | the new way writes, with a new number | it has moved; a part before it has not moved; too few days; too few cases |
| `WENT_BACK` | part | the old way writes again for this part and all behind it | the old way writes already |

A day is the number of whole days since 1 January 1970, from one calendar that the caller chooses.

- **When a part may move.** The last 7 days in a row each compared at least one case and left no difference that nobody
  explained, and all parts before it have moved. The landing order also needs 100 compared answers in all. The days of
  several parts may be counted side by side; only the moving goes in order.
- **What begins again.** A gap, a day without a case and a day with an open difference begin the 7 days again. They never
  begin the 100 again: the answers of such days count too.
- **The last days are the last ones.** The newest told day must be today or yesterday. `today` is an argument of
  `moveover_look`, and the day of `MOVED` is the same. A quiet week that ended long ago allows nothing.
- **One writer.** Each change of the writer gets the next number, one row of numbers for all four parts. The old way begins
  with 0. `moveover_writer` gives who writes and the number. `moveover_may_write` is true only for who writes now and with
  exactly this number. So a program of the new way that slept through a going back and a second move is refused, although
  the new way writes again.
- **Going back** needs no days and no reason, and takes along all parts behind; those that had moved get one new number. The
  7 days of this part and of all behind it begin again, also of a part that had not moved yet. The days told and the
  100 stay. The refusal means that there is nothing to do.

What the caller must do: tell each day once, after it ended. A day without a case may be told or left out, both begin the
7 days again. Ask `moveover_may_write` right before writing: this package stops nobody.

`moveover_put` writes a view as one line that names only what is missing, without a line end. A buffer of
`MOVEOVER_TEXT_BYTES` is enough for every view of `moveover_look`:

    landing order: day 5 of 7, 64 of 100
    tickets: waits for runs and reviews
    runs and reviews: may move

`tests/moveover_days_test.c` covers the 7 days and the 100 answers, `tests/moveover_refusal_test.c` the borders of a fact,
`tests/moveover_writer_test.c` the order of the parts, going back and the numbers, `tests/moveover_text_test.c` the line.
`tests/moveover_fuzz.c` enters random facts and checks: no byte changed by a refused fact, exactly one writer for each
part, numbers that never fall, the same bytes from the accepted facts, and the same state from a second computation.
