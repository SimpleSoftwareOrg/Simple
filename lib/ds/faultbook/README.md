# lib/ds/faultbook

Faults that got through, their kinds, and when one is finished: not when it is repaired, but when something stands guard against
its whole kind. The state is a fold over facts. Pure, no clock: each fact carries its day. The caller owns the state (491,544
bytes); all zero is an empty book.

`faultbook_apply` enters one fact. A refused fact changes no byte. The fields a fact does not name are not read.

| Fact | Fields | Effect | Refused |
|---|---|---|---|
| opened | fault, earlier, seen, tree, writer, day | the fault is open | no number, not said where it was seen, known, the earlier one is open, 1,024 held |
| kind named | fault, kind, tree, writer | counts for its kind, see R11 | the fault has a kind, no kind given, 4,096 kinds |
| answer chosen | fault, answer, check | a new answer or check drops the proof of the old one; the same answer again changes nothing with the same check, or with none once it was proven; before that, none takes the named check back | no kind yet, no such answer |
| proven | fault, check, day | the control of the answer is proven; a fault closed by an exception is now closed by its control | no answer yet, another check than the chosen one, a test without a check |
| excused | fault, yes, until day, day | the exception, or a newer one in its place | no yes, no end, the end is not after `day` |
| asked to close | fault, day | closed by its control or by its exception | see R9 |
| opened again | fault, day | an exception has ended, the fault is open | still open, not closed by an exception, not yet the day |
| sweep finished | kind | the next fault of the kind asks again | no sweep wanted |

A fact about a fault that is not in the book is refused, and so are a kind, an answer, a proof and an exception for one that its
control has closed.

## Rules

- **R9** `faultbook_may_close` says yes only with a proven control, or with an exception that has a yes and whose end day has
  not come. Kind and answer alone, that is a repair, are no reason. Otherwise it names what is missing.
- **The end of an exception.** From its end day on `faultbook_is_open` says open, also before anybody enters a fact. The
  caller asks `faultbook_ended` until it gives `NULL`, and enters "opened again" for each. A fault with a proven control does
  not come back.
- **R11** The second fault of a kind returns `FAULTBOOK_ASKS_FOR_A_SWEEP`: the fact is entered, and a sweep over all modules
  is wanted. `sweep` in the row of the kind names both faults and the runs that wrote them; none of these runs writes the
  sweep. A writer of 0 was not found. While the sweep is wanted, further faults of the kind ask for nothing. The first one
  after it is finished asks again and names itself and the fault before it.
- **A fault that comes back** is a new fault that names the old one as `earlier`. When a control had closed the old one, that
  control is marked `FAULTBOOK_CONTROL_NOT_ENOUGH`, in every fault of the same kind that the same check guards. An open fault
  with such a mark needs a new proof or an exception; a closed one stays closed. A control without a check is marked in the
  old fault only.
- **Answers** stand in the order in which they are preferred: made impossible by design, a line in an existing test, a smaller
  test, a new check, a limit, an alarm, a rehearsal. The book takes any of them. The second to the fourth need a check in the
  proof.
- **Writer and tree** may come at the opening or with the kind. The later one counts; 0 changes nothing.
- **Room.** 1,024 faults are held: the open ones and those closed by an exception, because they can come back. A full book
  refuses a new fault with `FAULTBOOK_FULL`. Faults closed by a control stay in the other rows, at least 1,024 of them; the
  one closed first leaves first. A new fault may name an earlier one that has left: then nothing is marked. Kinds never leave.

The caller says whether a control is proven and whether a yes was given, for this fault and this day. It never uses the number
of a fault twice.

## Tests

| Test | Covers |
|---|---|
| `faultbook_r9_test` | R9: what closes a fault, the exact day an exception ends, proof and answer |
| `faultbook_r11_test` | R11: one sweep, both writers, again after a finished one |
| `faultbook_return_test` | a fault that comes back, and how far the mark reaches |
| `faultbook_limits_test` | a full book, which row leaves, too many kinds, incomplete facts |
| `faultbook_fuzz` | any facts: nothing closes without its reason, one sweep at a time, right counts, no byte changed by a refused fact, the same state from the same facts |
