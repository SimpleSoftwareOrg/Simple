# lib/ds/faultbook

Faults that got through, their kinds, and when one is finished: not when it is repaired, but when something stands guard against
its whole kind, and that guard is in the tree. The state is a fold over facts. Pure, no clock: each fact that needs a moment
carries it, in microseconds. The caller owns the state (802,848 bytes); all zero is an empty book.

`faultbook_apply` enters one fact. A refused fact changes no byte. The fields a fact does not name here are not read.

| Fact | Fields | Effect | Refused |
|---|---|---|---|
| opened | fault, item, project, earlier, seen, tree, writer | the fault is open | number, item or project is missing, `earlier` is the fault itself, `seen` above 7, fault or item known, 1,024 held |
| kind named | fault, kind, tree, writer | counts for its kind, see R11; another name leaves the old kind, the same name again adds nothing | no kind given, 4,096 kinds, 4,096 sweeps |
| answer chosen | fault, answered, answer, check, item | what shall guard, and the item in which it is made. Each newer answer takes the place of the older one, and the proof of that one is gone | no kind yet, no such answer, no number, no item |
| proven | fault, answered, check | the control of this answer is proven | no answer, another answer than the newest, another check, a test without a check |
| excused | fault, yes, until, now | the exception, or a newer one in its place | no yes, no end, the end is not after `now` |
| asked to close | fault, now | closed by its control or by its exception | see R9 |
| opened again | fault, now | what closed the fault does not hold any more, the fault is open | still open, or it still holds |
| item waits | item | the item of the fault waits for the word of the book | not the item of a fault |
| item goes to landing | item | the item of the fault is on its way into the tree | not the item of a fault |
| work ended | item, work, done, fault | a piece of work is closed, see "Landed"; `fault` is the one whose guard it was wished for, or 0 | no item, no fault rests on it |
| work went back | item | its landing holds no more, see "Back" | no item, no fault rests on it |
| is a double | fault, other, now | closed for good; the other one goes on | the other one is not in the book, or leads back to this one |
| was none | fault, yes, now | closed for good: an owner said it was no fault | no yes |
| sweep asked | kind, project, now | the sweep is out | none is wanted now |
| sweep finished, sweep not taken | kind, project | the sweep is over, or lost | none is out |

A fact about a fault that is not in the book is refused, and so are a kind, an answer, a proof, an exception, "double" and "none"
for one that is closed by its control or for good.

## Rules

- **R9** `faultbook_may_close` says yes only when the item of the fault waits or has ended, and there is a proven control that
  has landed, or an exception that has a yes and whose end has not come. Otherwise it names what is missing. With both, the
  control counts.
- **Landed.** A guard that was made in the item of the fault itself has landed when that item went to its landing and waited after
  it. One made in another item has landed when that piece of work ended as done and could land: `ALWAYS_LANDS` says that no way
  to its end goes round a landing, `MAY_LAND` that it is the item of a fault, which counts only when the book heard of its
  landing. Anything else lands nothing. When the work ends without a landing, the answer of a fault that is held falls, and the
  proof with it. The same happens when the item of the fault waits without a landing and the guard was made in it.
- **Work before the answer.** The end of a piece of work counts for the faults whose answer names it at that moment, and for the
  fault it was wished for, when no other work has an answer for that one. The book remembers one such landing for each fault, the
  last one.
- **Back.** Work that goes back has not landed, also when its own fault is over. Answer and proof fall for the fault of this item
  and for each one whose guard was made there, a double and one that was none too. One that its control had closed is open from
  this moment on. One closed by an exception, as a double or as none stays closed. A waiting item is at work again; one that has
  ended is not.
- **What holds no more.** `faultbook_is_open` says open from the moment an exception ends, and from the moment a control is taken
  out, before anybody enters a fact. The caller asks `faultbook_next_to_open` until it gives `NULL` and enters "opened again" for
  each, then `faultbook_next_to_close` in the same way with "asked to close": a fault whose control was taken out closes again
  while its exception runs.
- **R11** The second fault of a kind returns `FAULTBOOK_ASKS_FOR_A_SWEEP`. There is one sweep for each kind and project, and one
  is wanted in the project of the new fault and in that of the first one. `faultbook_next_to_sweep` gives the next one, with the
  first fault of the kind and a second one, at least one of them from this project; neither writer does the sweep. The caller
  sends it off and enters "sweep asked". A writer of 0 was not found. While a sweep is wanted or out, further faults ask for
  nothing. After a finished one the next fault in this project asks again. A lost one is wanted again 24 hours after it was
  asked for, while two faults have the kind, one of them lies in its project, and the second one is still in the book.
- **Doubles and "none"** do not count for their kind.
- **A fault that comes back** is a new fault that names the old one as `earlier`; a double leads to the one that went on. When a
  control had closed the old one, that control is marked `FAULTBOOK_CONTROL_NOT_ENOUGH`, in every fault of the same kind that its
  control closed with the same check. Those stay closed. Held faults of the kind with this check lose their answer and need a new
  one. A control without a check is marked in the old fault only. An older fault that is still open marks nothing.
- **Answers** stand in the order in which they are preferred: made impossible by design, a line in an existing test, a smaller
  test, a new check, a limit, an alarm, a rehearsal. The book takes any of them. The second to the fourth need a check in the
  proof.
- **Writer and tree** may come at the opening or with the kind. The later one counts; 0 changes nothing.
- **Room.** Held are the open faults and those closed by an exception, because they can come back. At 1,024 a new fault is refused
  with `FAULTBOOK_FULL`; one whose control is taken out comes back also above that. The other faults stay in the rows that are
  left; the one closed first leaves first. What has left cannot open again, and a word about its item is unknown. Its kind still
  counts it, and keeps of those that left the one that had the kind first. Kinds and sweeps never leave.

The caller says whether a control is proven and whether a yes was given, for this fault and this moment. It never uses the number
of a fault or of an answer twice.

## Tests

| Test | Covers |
|---|---|
| `faultbook_r9_test` | R9: what closes a fault, the exact moment an exception ends, proof and answer |
| `faultbook_landing_test` | which landing makes a proven control count |
| `faultbook_back_test` | work that goes back, before and after the fault was closed |
| `faultbook_kind_test` | another name, the same name, doubles, "none", writer and tree |
| `faultbook_r11_test` | R11: one sweep for each kind and project, finished, lost and asked again |
| `faultbook_return_test` | a fault that comes back, and how far the mark reaches |
| `faultbook_limits_test` | a full book, which row leaves, too many kinds and sweeps, incomplete facts |
| `faultbook_model_test` | 30,000 drawn facts against a slow second model that keeps the moments of all facts; the entered facts alone give the same bytes again |
| `faultbook_fuzz` | the same model with any facts |
