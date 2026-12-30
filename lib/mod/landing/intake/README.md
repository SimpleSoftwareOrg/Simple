# lib/mod/landing/intake

The way of a change from its offer to its place in the line of its project. Pure, no I/O. The records are those of
`lib/mod/landing/catalog`; this module writes `offered`, `answered`, `fit_wanted`, `joined`, `held` and `left`.

- **An offer** (`brought`) gets a number and the trial whether it fits *latest* starts in the same step. The reader starts
  on the same `offered`, the build on the answer of the trial. Neither waits for the other.
- **A place** (`joined`) needs a reader's yes for exactly this change, version and commit, and a trial that fits the *latest*
  of now. The author, by run or by person, is no reader. An offer without a run and without a person is refused, because then
  nobody could tell the author from a reader. Who offered any version of this change is no reader of it, nor is who offered the
  same commit under another word, as long as this module remembers that offer (see below). An offer that says it takes a landing
  back needs a reader like any other.
- **Protected files** need more: two readers, or an owner and a reader. An owner who is the author needs two readers. What the
  trial does not know counts as "an owner". `held` says what is missing, and comes again with `why` 0 when nothing is.
  One person may be the owner who agrees and the reader, if the change is not their own.
- **The class** a yes names stands in `joined`. When it comes after the place, a second `joined` for the same place says it.
- **A new version** ends the old one: its yes, its trial and its place. A word (`item-N`, `pr-N`, `push-N`) leads to the
  same change again also after it went back. After a landing it starts a new change. The last 1,024 versions that were
  replaced, went back or landed are remembered, over all projects.
- **When latest moves,** the first four of the line are tried again, the very first one before all others; the rest when they
  come near. Each keeps its place. An answer for an older *latest* says
  nothing. A trial that ended without an answer comes again after 10 s, then 20 s, up to 600 s; one that never ends
  is asked again after 3,000 s, and counts like one without an answer. When its "it fits" still comes later, for the same *latest*, it
  counts. While the wall clock cannot be read no trial is asked for.
- **The first of the line does not stop the others:** after three trials in a row without an answer it is `held` with `why` 5 and loses
  its seat, but only when a trial of another change of the project has answered since the first of the three: that one is the witness that
  the machine works. The witness sets the count back to 0 and lets the change try again at once, so it has three fresh trials before it is
  held. Its trials go on, up to 600 s apart; the first one that says "it fits" gives it a new seat behind the others. A change without
  a seat is `held` the same way.
- **Without a witness nobody is held.** `intake_is_silent` says so for a project, and `order` turns the door by it. While that door is
  shut, or the one for a missing *latest*, all other waiting changes of the project are asked in turn, one after the other in the order
  of their numbers and round again: the first at once, the next ones after 10 s, 20 s, up to 600 s. So one that would answer is found
  after at most as many questions as changes wait, whoever leaves meanwhile. A landing begins the pauses anew. The place and the
  result of a change that fits already stay, and its own silence is never held against it. The commit of another change that gets its
  answer is a witness too. A trial that a landing has overtaken is no failure, and "the newest commit is not here" is no witness.
- **A machine that answers only now and then** looks like changes that never answer, because each answer is a witness against the others.
  With a random answer in two attempts nearly all of 12 changes land; in three, one of them goes elsewhere; in five, four do not land, and
  in one course of three two changes in a row are lost, so the door shuts until a person opens it; in eleven, three land.
- **While a landing of a project is open,** no change of this project joins, leaves or gets a new version. A no or a wish to
  leave is answered "taken for later" and comes into effect when the landing is over, unless the change has landed. Up to 16 go
  at the end, four after a landing, the others with the next ticks of the clock; `intake_may_land` says no to them until then.

## Many projects

One module serves up to 32 projects; each has its own *latest*, its own open landing and its own numbers of landings. The
numbers of changes and of seats count over all projects, so a record that names a change needs no project beside it.
A word belongs to its project.

## Costs a try, or not

| `left.why` | When | Costs |
|---|---|---|
| does not fit | conflict with *latest*, or a table has to be made again; with the paths | yes |
| a new version | the same word with another commit | no |
| a reader said no, stopped | `not_agreed` | no |
| withdrawn | `wished` | no |
| refused | the program that moves the branch refused it, with the digest of what it printed, for the first 16 | no |
| not here | this copy has no such commit; the one who pushed pushes again | no |

When the newest landed commit itself is missing (`fitted.result` 7), that is treated like no answer: the trial comes again after the same
pauses, and nobody is held without a witness. Only the door has another name; `order` shuts it after the first one.

A red goes back through the module that asks for builds; its `left` ends the change here too.

## Limits

256 changes on the way over all projects; one more is refused as "full" and may be offered again. Not in it yet, and refused
with `why` 13: a change held behind another one, a wish to be first, a yes that lets folders break, a landing taken back by
rule, a reading after the landing.

`tests/intake_orders_test.c` runs through all 2,520 orders in which yes, trial and build of two versions can arrive with the
new version between any two. `tests/intake_fuzz.c` mixes all records for two projects, looks for a yes of an author, and folds the log
again at the end.
