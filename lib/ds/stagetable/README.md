# lib/ds/stagetable

How a piece of work goes from step to step, as constant tables. A new kind of work is a new table and no new code. Pure:
no state, no clock, nothing changes at run time. Who does the work and how often it is tried is the caller's matter.

## The tables

| Table | Stages when all goes well |
|---|---|
| full | analysis, examples, systems, designs, design check, drawings, drawing check, look at the drawings, empty modules, critics, split, children, readers, *last part* |
| small | analysis, examples, repair, rule check, readers, *last part* |
| *last part*, the same rows for both | landed, live for one, example results, approval, to more people; "off again" only after *send back* or a fault |
| part | design, design check, empty modules, critics, split and children when it has parts of its own, build, rule check, readers, landed |
| incident | look, name the kind, repair with its guard, readers, landed, guard |
| investigation | investigate, readers |
| goal | analysis, examples (what "reached" means), children, approval. Its children reach people by their own tables |
| held test | look, repair, rule check, readers, landed. How long the test is held is not in here |

`stagetable_pick` chooses full or small. Unknown counts as yes, and one yes means full. The first two stages are the same in
both. `stagetable_grown` says where a small piece goes when its finished change needs the full table after all: to "systems",
or to the same stage when nothing is built yet. After the readers it stays where it is.

## A row

A stage, its worker and `doer` (role, check, question or system), the paper it gets and must hand in, and what follows.
`follow` has one place for each answer, in the order of `stagetable_answer`. `stagetable_next` gives a stage, or the reason
why there is none:

| Reason | Meaning |
|---|---|
| `CLOSED` | the piece of work is finished |
| `GOES_UP` | the level above has to think again |
| `AGAIN` | a new try of the same stage; the caller counts it |
| `ASKS` | the stage stays open until its question is answered |
| `RESTS` | the stage waits until the limit is lifted |
| `NOWHERE` | the table has no such stage, or there is no such answer |

- **Undone.** `stagetable_undone` says where the work goes when something reached is lost again, for example a version that
  was stopped while the person looked at it. `STAYS`: nothing there can be lost.
- **Silence.** `stagetable_silence` gives the minutes after which no answer counts as "done", or `STAGETABLE_WAITS`. Only
  the examples and the look at the drawings go on, after one day. A stage of another system ends only by its word.
- **Side by side.** The stages of a table stand in one line. `stagetable_may_run` says which later stage may run already
  while one is open; every open stage has to allow it. While the examples are open all goes on up to the critics. While the
  drawings are open the empty modules and the critics go on, and parts without a screen are split and built. Unknown
  counts as with a screen. When the open stage ends, the caller passes the stages that have ended already.
- **Approval.** `asker` says who opens the question: for a running change the side of the release, else this system.
- **Already so.** "No change needed" in an analysis goes to the examples, like "done": the person sees what should hold
  before anything is built. An agent alone never closes the wish of a person.
- **A program that says "no change needed" has checked nothing**, and is asked again. Only the example results may be
  empty, when no example was confirmed.

`stagetable_sound` checks a table and names the first fault and its stage: an answer without a row, a stage that is not
reached or has no way to the end, a person asked twice in a row about the same paper, a program without the name of its
check, silence that ends an approval or a stage without a person, a wrong shape (1 to 24 rows, each stage once, no row that
leads out of the table). `stagetable_digest` is a SHA-256 over all fields, so a decision can name the table it was made with.
The numbers of stages, answers and tables go into records: new ones are added at the end.

## Tests

| Test | Covers |
|---|---|
| `stagetable_sound_test` | the seven tables, and a planted bad table for each fault |
| `stagetable_last_test` | approval, off first, closed only at the end, what is lost again, the guard of an incident |
| `stagetable_way_test` | the order of each table, rule check, drawings, examples, what goes side by side |
| `stagetable_pick_test` | full or small, and from small to full |
| `stagetable_walk_test` | every order of answers with at most 3 that do not lead on ends within 200 steps |
| `stagetable_digest_test` | every field counts |
| `stagetable_fuzz` | changed tables: `stagetable_sound` agrees with a second plain computation |
