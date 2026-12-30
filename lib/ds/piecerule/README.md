# lib/ds/piecerule

May a piece of a larger plan go on, or must a person look at it? Pure, whole numbers only, no state and no clock. It stops
nothing by itself: it gives a word and a reason.

`piecerule_judge(piece, limits, today, answer)` takes the first line that holds:

| | Verdict | Reason | When |
|---|---|---|---|
| 1 | may not start | no agreed size | `agreed_lines` is 0, also for a piece that runs already |
| 2 | stop and ask | no first use | 12 days or more since the start, and no real use |
| 3 | stop and ask | larger than agreed | more than 1.5 times the agreed size |
| 4 | soon | no first use | 9 days or more since the start, and no real use |
| 5 | soon | larger than agreed | the agreed size is reached |
| 6 | goes on | none | else |

- **A first use ends the days, not the size.** A used piece is still stopped when it grows too large.
- **The three limits are input**; `piecerule_usual` gives 12 days, 9 days and 1500 thousandths. A caller who gives another
  number of days for the stop gives the one for "soon" too.
- **Days are numbers of the caller**, all counted in the same way. `PIECERULE_NO_DAY` as start: not started yet, so no days are
  counted. As use: not used yet.
- **Contradicting days are refused** with `false`, and the answer stays as it was: a start or a use after today, a use before
  the start, a use without a start, and `PIECERULE_NO_DAY` as today. A wrong day is never read as "all is well".
- `lines` 0 also stands for a size nobody measured; then only the days are judged.
- The numbers of verdicts and reasons are those of `planwork.piece_judged`.

What a first use is, what a piece costs, and who hears of it is the work of others.

`tests/piecerule_test.c` covers each border. `tests/piecerule_fuzz.c` compares the answer with a second plain computation.
