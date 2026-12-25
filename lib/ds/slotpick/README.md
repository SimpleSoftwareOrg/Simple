# lib/ds/slotpick

Which warm build folder ("slot") takes the next question. Pure: no clock, no files, no memory of its own. It makes no slot, deletes none
and measures nothing.

`slotpick_choose(table, question)` goes from top to bottom:

| | Case | Answer |
|---|---|---|
| 1 | The question decides a landing | NEW, `FOR_LANDING`; the table is not read |
| 2 | More than 16 rows | WAIT, `TOO_MANY` |
| 3 | A free slot of the same project with the same modes | TAKE, `OWN_PROJECT` |
| 4 | `room`, and fewer than 16 slots | NEW, `NO_WARM_ONE` |
| 5 | A free slot of the same project with other modes | TAKE, `OTHER_MODES` |
| 6 | A free slot of another project that may go | TAKE, `OTHER_PROJECT` |
| 7 | Nothing of this | WAIT: `KEPT_FOR_OTHERS` when a free slot fits, else `ALL_BUSY` when a busy one does, else `NONE_FITS` |

- **Only slots with the same trust group and the same engine count.** Among several in one line: fewest files that differ (`differ`), then
  the longest unused, then the first. The same tree counts as 0 files. A count that nobody made is all ones and comes last.
- **A slot of another project may go** when it was unused for 3,600 s, or for 60 s while its project has a second slot, busy or free, of the
  same group and engine. A use later than `now_s` (the clock went back) counts as 0 s ago.
- **Unknown never equals unknown**: project 0, trust group 0, a digest of zeros. A question that is all zero is one for a landing.
- **A row with project 0 is an empty place**, as in `lib/drv/outindex`, so all 16 rows can be copied over and the numbers stay the same.
  While it is busy, somebody makes a slot there: it counts as a slot, and as one to wait for.
- **A landing never gets a used slot, also when there is no room.** NEW then says only that no used slot will do; making room is the task of
  the caller. `room` says that the caller measured memory and disk and one more slot fits.
- **A new slot goes before one with other modes**, so both stay warm.
- **`NONE_FITS` does not end by waiting.** No slot has the group and engine of the question. The caller must make room.
- **Ask and take under one lock**, or ask again when another program took the slot in between.

## A made-up day

Seed 1134, three projects, at most 6 slots, 2,695 questions that decide no landing: 71.2% got a slot of their own project (51.1% with the same
modes, 20.1% with others), 11.6% one of another project, 0.2% a new one, and 17.0% had to wait. It shows the rule at work and is no measurement.

## Tests

| Test | Covers |
|---|---|
| `slotpick_choice_test` | each line of the table, the order inside a line, unknown values, empty places |
| `slotpick_keep_test` | when a slot of another project may go, at 59, 60, 3,599 and 3,600 s |
| `slotpick_day_test` | the day above; no project loses its last slot within an hour of its use |
| `slotpick_fuzz` | any table against a second plain computation of another form |
