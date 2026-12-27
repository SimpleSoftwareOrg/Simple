# lib/mod/landing/order

Brings the first change of a line to *latest*: asks for its proof, lets the commit be made, opens the landing, and says how it ended. Pure,
no I/O. The records are those of `lib/mod/landing/catalog`; this module writes `asked`, `listed`, `check_named`, `told`, `dropped`,
`opened`, `landed`, `door`, the `left` with `why` 2 and 13 to 16, the `fit_wanted` for a commit, and the `answered` of a stop and an open.

One change at a time for each project. A change begins only when it is the first of its line, its trial fits the *latest* of now, and no
door is shut. Each stage waits for one record:

| Stage | Asks for | Goes on with |
|---|---|---|
| `LISTS` | which tests the new tree and *latest* require (`asked` form 2) | `answer_came` with both lists in one text |
| `BUILDS` | is the new tree green (form 1) | `answer_came` with the stored answer |
| `COMMITS` | the commit on top of *latest* (`fit_wanted` 2) | `fitted` with the same tree |
| `HOSTED` | is the hosted run of exactly this commit green (form 3) | `answer_came` |
| `MOVES` | the move (`opened`) | `said` |

## Two proofs

A landing needs both: the answer of our own build and the hosted run. `without_hosted` in the settings of a project leaves the second one
out. Only 1 does; 0 asks, so a setting somebody forgot asks. Turning it off is the decision of the owner.

**The build** is judged by `lib/ds/landproof` against the question and the build order this module writes again from its own state. The
question takes no stored result, so an answer with one is refused there. After that it has to have run at least `checks` checks that are
not on trial, and to name nothing under "not covered".

**The hosted run** answers in the same form. It has to name the key below, at least `hosted_checks` jobs, as many covered as required,
nothing under "not covered", no red, and no check that is red or did not run.

## What an answer leads to

| Answer | Then | Costs the author a try |
|---|---|---|
| green | the next stage | |
| red with names | the change goes back, the next one begins; not when it has a new version or is held by now, then nobody goes back | yes |
| not proven because of the change: a test cannot run here, a check is missing, nothing is required | the change goes elsewhere | no |
| not proven otherwise, a lower level, another question, a fault of the machine, not readable, no answer in time | asked again after 10 s, 20 s | no |
| the third of those in one stage | the change goes elsewhere; the second change in a row shuts the door. For a commit see "When the trials are silent" | no |

"Elsewhere" is `left.why` 13 to 16: the change is not red, but it does not land by this line. It goes the way of the hosted checks, with a
person, and the number says why: 13 a protected file, 14 it cannot be proven here, 15 no usable answer three times, 16 the move did not
come about.
A second change in a row that is lost with 15 or 16 is more likely the fault of our machines than of two changes, so the line stops with the
reason `STOPPED` until a person opens it.

**When the trials are silent** nobody is blamed without a witness. The program that tries a change and makes its commit is the same for all
changes of a project. So when three trials of a change, or three commits, bring no answer and nothing has answered since the first of them, it
may as well be the machine: the door shuts with `TRIALS_SILENT`, everybody keeps the seat, and the asking goes on, up to 600 s apart. The
first answer opens the door again, without a person. While it is shut `intake` asks all waiting changes in turn, so one that answers is
enough. An answer to any trial of the project is the witness, for a commit also one of the same change: from then on three more without an
answer are the fault of this change. A missing *latest* is treated in the same way. `intake` then holds the change (`held.why` 5) and the next one goes on; a commit goes elsewhere with 15. A change that
is held is not lost, so several of them shut no door.

**A sealed file** in a change leads there at once, before anything is asked. What is sealed says `fitted.protected`, which the trial reads
from the list in *latest*, never from the list in the change. Only "nobody" lets a change through here: also "not known" does not.

## What ends a try from outside

A change that goes back, gets a new version or is held, and a *latest* that has moved, end the try: the build is `dropped` and the line looks
for its first change again. An open landing is never dropped. Only `said` ends it: done, or done before, lands; refused, not done, or
moved by somebody else opens no second one by itself before a pause, and at most 5 times. "Not known" leaves it open, because the hands go on
with the same order.

**What lands is what was opened:** `landed` takes its number, commit and tree from `opened`, never from the word of the program. A program
that names another commit has found the branch further on: the landing counts, and the door shuts. When the branch is read while a landing is
open (`moved_outside`), *latest* goes to what was read, and the landing keeps its number; `landed` never sets *latest* back, here and in
`intake`. So our own move, seen before its `said`, is no second landing.

Two kinds of reasons shut the door of a project. The first kind waits for a person, who opens the door with the reason that shut it:

| Reason | When |
|---|---|
| `OTHER_WRITER` | the branch was moved by somebody else, or stands at another commit after our move |
| `OLD_NUMBER` | the program says that the line has to stop |
| `WRONG_TREE` | the branch stands at another tree than the one that was proven |
| `STOPPED` | a person, or two changes in a row that are lost with 15 or 16 |

The second kind is about our machines and never waits for one certain record. Whether it holds is worked out anew from the state at each
tick, and once a minute while the trials bring no answer, so it ends by itself whatever has left, was replaced or was held meanwhile. At most one of
them holds at a time, the first of this table, and none when no change of the project is left. A person may open it too; it shuts again
while its cause is there.

| Reason | While |
|---|---|
| `NO_SETTINGS` | the settings of this project have a gap; or for 10 minutes after no build order could be written from them, then it is tried again |
| `LATEST_NOT_HERE` | the newest answer about the *latest* of now says that our copy has not this commit |
| `TRIALS_SILENT` | the trials bring no answer, see above |

A stop does not end what is under way in the hands. Several reasons can hold at once; the door is open when the last one is gone.

## What the asker has to do

- **Lists:** `answer` holds two lines, each with a line feed at its end: the tests that `tree` requires and those that `ahead` requires, found
  with the program `look` of the settings. Names stand in the order of their bytes, one space between two, no name twice; a line may be
  empty. `key` is `asked.key`, the key of the build order for the tree with `kind required`. The build finds the list again by itself, so a
  wrong one leads to a fault and never to a landing.
- **Hosted:** `question` is the id of the commit. `key` is the SHA-256 of `hosted-1`, `project NAME` and `commit git:HEX`, each with a line
  feed at its end. The answer names it as its own key.
- **An answer for another key says nothing here**, nor does one for a build that is over.

## Settings

`landing.order.projects` holds up to 32 projects: image, build program, look program, rules, judge, number of checks, limit of a build,
number of hosted jobs, `without_hosted`. They come from the first state of the module and stand in no record. A project without
settings here or in `lib/mod/landing/hands` never begins, nor one with a gap in them: a digest, the number of checks (1 to 64), the limit, the number of
hosted jobs (unless there is no hosted run), the repository, the name for the builds, the memory. It says so once, with the door, as soon as a
change is offered, with a seat or without one, and holds up no other project.

## What the records do not say

- `wished` has no project: opening the door for one reason opens it for this reason in every project.
- A stop reaches the projects that are known by then. One whose *latest* is read for the first time after it begins with an open door.
- A project whose *latest* was never read has no line here and no door: its changes wait, and nothing here says so.
- `opened.build` is our own build. The hosted one is found by `asked` with `form` 3 and the commit.

## Limits

At most two projects act at one tick; the rest a second later. This and the same bound in `hands` keep the largest step below the limit of
a system. Starts happen at ticks; only the build follows its lists in the same step, and not with a shut door or an unknown clock. A build has its limit and 15 minutes, a commit 50 minutes, a hosted run two hours and 15 minutes. While
the clock is unknown nothing begins and no wait ends. The newest 256 names of checks are remembered; an older one gets a new number. Tests that
are gone may fill 65,536 bytes; more are a fault each time.

A change that brings nothing new, because its content is in *latest* already, fits, but the trial cannot say whether it touches a protected
file. So it waits for an owner in `intake` and never comes here by itself.

Not in it yet: a wish to be first, stacks, clearing a red, remembering the reds of an old version, an answer that is withdrawn after the
landing was opened, a word about answers that came too late, the reasons "one copy" and "not told".

`lib/sim/landline/tests/landline_test.c` runs `intake`, `hands` and this module together on the real host with a simulated disk: 200 changes land in
order and each red one goes back with its reason and the next goes on. With 60 changes the server starts again after every 41st input, with
two changes after every single one, with the same result each time.
It also stops the program of the trials for 20 seconds to 11 hours, after a landing and at a commit: nobody loses the seat, and all
land in order without a person. Of six changes up to five never get an answer, and the others land.
`tests/order_fuzz.c` mixes all records for two projects: nothing is opened without the proofs of exactly this tree, nothing lands twice.
