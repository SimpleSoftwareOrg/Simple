# looks

`looks.book` is the pure module that notes who opens protected content, before it is shown, and that says yes or no. **It never sees the
content**, and no event has a field for it. The events are those of `catalog`; who sees what is the table of `lib/view/sight`. Storing the
content and showing it are the work of others.

| Part | Content |
|---|---|
| descriptor | `looks_module`; state `looks_state` (2,056 bytes), no scratch |
| `looks.day` | for 128 people: the day, how often they opened something on it, how often they were refused after the 200th; and how many questions of this step have no note yet |
| slots | the two of the catalog in their order |
| reads of others | `members.members` (`people_members`), as it stands when the question arrives |
| `looks_begin`, `looks_may_open` | for the asker: a question that waits, and whether a note opens it |

## Handler and fold side by side

The handler sees the state before its event. Its note is folded in the same step.

| On | Handler | Fold of `looks.day` |
|---|---|---|
| `looks.asked` | exactly one `looks.noted` with the number of the question in this log | one more without a note |
| `looks.noted` | nothing | one less without a note. *Opened*: the count of this person and day goes up. *Refused* with 200 on this day: named as over. *Shape only*: nothing |
| `rt.step_refused` | nothing | none waits for a note |

Both sides ask the same function what the row of a person is worth on a day (`turned_to`). So a replay and a new day give the same count.

| Who asks | Answer |
|---|---|
| an owner, as a person | *opened*; *refused* after 200 on this day, without a known time (also before 1970), and when the list is full |
| any other person, or a number that is not here | *refused* |
| an agent, whoever stands behind it | *shape only* |
| a machine, whoever stands behind it | *refused* |

## Rules

- **The note comes first (R16).** The module says nothing but the note. A driver hears it as an outlet, and another system over a route: both
  only after it was stored. When the store fails, nobody hears a yes.
- **A day** is a day of UTC, by the time in the head of the event. The 201st opening of a count is refused. The first opening on a later day
  begins a new count and forgets the old one.
- **A clock that goes back** to the day before stays in the count of the later day. A later day that is full stays full. But when the clock
  goes back after the first opening of the new day, the rest of the new 200 can carry the time of the old day: up to 399 openings with the
  time of one day. Over one such midnight the two days together give at most 400, as they do with a right clock.
- When it goes back further, the later day was wrong: the count goes on at the earlier one with the next opening or the next refusal over the
  200, so nobody is locked out until a far day. A clock that then jumps to the later day once more begins a new count there.
- **Several questions in one step** are answered before the first note is folded. So each open question of the step counts as an opening, whoever
  asked it. Near the limit this can refuse too many, never
  open too many.
- **128 people.** A place is given away only when none is empty and its day is at least two days ago. Is there none, the opening is refused.
- **Named to the owners.** `over` in `looks.day` is the number of refusals after the 200th opening of that day, whatever else speaks against
  them. A page for the owners reads it; this module sends no message. The row begins anew with the next day on which this person opens
  something; the notes stay for ever.

## What an asker does

Only the system that is named in `system` asks and waits. It keeps the question with `looks_begin`, sends `looks.asked`, and gives each
`looks.noted` once to `looks_may_open(waits, count, noted, &place)`. **Only true lets the content out, once.**

- **A driver never gives it a delivery with `again` true.** After a start `lib/rt/evhost` delivers the notes of the last step group once more.
  A question that still waits in the memory of the driver, about the same thing, would open with that old note and have none of its own.
- A question that got no answer before the host closed is over: drop its wait and ask again. This also holds when its note was stored and
  comes only with `again`.
- A note ends one wait, the first with the same tap, event, system, person, kind and reason; `place` says which, `count` means none. The number
  of the question is not compared: an asker in another system does not know it.
- `noted` does not say of which class the asker was. *Opened* never fits the wait of an agent or a machine. When a person and an agent ask the
  same at once, different taps tell them apart; without them the content may stay closed, never open for the agent.

## Tests

| Test | Covers |
|---|---|
| `looks_answer_test` | each row of the second table, the fields of the note |
| `looks_day_test` | the 200, midnight, a start in the middle, clocks that jump, several questions in one step, a full list |
| `looks_wait_test` | one note opens once, another note not at all, never for an agent |
| `looks_store_test` | a real host on a disk that fails at each sync and a machine that dies at each step: nothing is shown without a stored note; a note heard again opens nothing |
| `looks_fuzz` | any askers, times and people against a second count; each note opens at most once; the same state after a refold |
