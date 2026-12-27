# lib/mod/landing/hands

Runs the two programs that touch a repository: `landing-fit` (do these changes fit?) and `landing-move` (move the line). Pure, no I/O:
it asks for a stored text and a started program, and turns what comes back into one record. The records are those of
`lib/mod/landing/catalog`; this module writes `run_over`, `fitted` and `said`.

`fit_wanted` or `opened` → the order as a text (`lib/fmt/landorder`) in `io.blob_part` and `io.blob_close` → `io.blob_stored` →
`proc.start_wanted` with the digest of the order as argument → `proc.output_stored`, then one end → `run_over` → `fitted` or `said`.

## What an end means

An answer counts only when the program ended by itself, its output is one whole piece, the output reads as an answer, and it names the
digest of this order. Everything else is "not known", never a yes and never a no.

| The run | A fit | A move |
|---|---|---|
| ended, whole answer, any exit code | what the answer says | what the answer says |
| ended, no output, half of it, cut, lost, two pieces, another order | `NOT_KNOWN` | `NOT_KNOWN` |
| signal, killed, out of time, nobody knows, a new start of the server | `NOT_KNOWN` | `NOT_KNOWN` |
| not started, first try | `NOT_KNOWN` | `NOT_DONE` |
| not started, a later try | `NOT_KNOWN` | `NOT_KNOWN` |
| the order could not be written or stored, or its project has no settings any more, first try | `NOT_KNOWN` | `NOT_DONE` |

A fit is over after its answer; who wanted it asks again. A move that is not known may have moved the line, so the same order is started
again by itself after 10 s, 20 s, up to 600 s, until a whole answer comes: the program answers "was done" when it was. Nothing here ends
that: the number of tries stands in `said.try`, and whoever shows the line has to show a move with many tries to a person.

`NOT_DONE` means that the line was surely not moved: no program ran for this order, or the program says so itself. At a later try its word
counts only when it saw the line at the old commit and no lock of git in its way. In every other case the first try may have moved the line,
and that is "not known".

## A program that hangs

The process driver promises one end for each start, and a new start of the server ends all. So no clock ends a run here: a wall clock that
jumps would start a second program beside the first. A program that is still there after 1,200 s, counted by the seconds of the ticks and not
by the wall clock, is told once as `run_over` with `how` 6. It still runs then: nothing else starts for its project until its end comes, or a
person ends it, or the server starts again. Other projects go on.

## What an answer has to say

- **A fit:** one `fitted` for each step. "Fits" needs a tree for every change of the order, and a commit for each when commits were
  wanted. A conflict names the step where it stopped; the steps before it fit. The other change of a conflict must be one ahead of it in
  the same order. "Not here" counts against a change only when the program says that the commit of a change is missing and the order has one
  change. When the newest landed commit is missing, `result` is 7: that is never the fault of a change.
- **Paths and folders** have 2,048 bytes each. Paths that have no room are counted in `more_paths`; folders that have no room become the
  root, which means everything. A conflict of which no path has room names the root and counts all paths.
- **"Make again"** names no targets in the record; they stand in the stored output.
- **A move:** `tree` stands only when the line is at the commit of the order. A refusal needs a word this module knows. A change stands
  beside it only when the program named one of this order.

## What stands in the order of a move

The question and the build order that were asked (`asked`), the stored answer, and each yes that was taken for exactly the offered
commit. The build order is written again from the question and the settings, always with the modes `release+san` and with the git ids of
the trees on the left of their fields, because `lib/ds/landproof` takes no other. Its key must be the key that was asked, else the order is
not written. So whoever writes `asked.key` has to use `hands_build_order` or the same rules. `landing-move` checks all of it once more by itself.

## Limits

One program at a time for each project, moves before fits. 48 orders on the way over all projects, 16 of them fits. One move more is answered
"not done" at once. Up to 48 fits more are answered "not known", from the next tick on; a fit beyond those gets no answer, so who
wants a fit needs an end of its own for the wait. **A tick ends at most two orders** and wakes again after a second for the rest, because
each end leads to long records in other modules and all of them stand in one step. Of the programs that begin to hang at the same
time two are told at once and two more at each next look, up to 600 s later each time. Moves of a project without settings come last, so they
take no end from a project that has settings; among themselves they can keep the others waiting while the wall clock cannot be read. While the
wall clock cannot be read such a move is told "not known" at every tick. A start ends nothing by itself: the runs it cut off are ended by the
ticks after it. 256 changes with four yeses each and four more that wait for their answer. 64 questions: when
all are taken, the project with the most loses its oldest one. 32 projects.
The settings of the projects (`landing.hands.projects`) come from the first state of the module and are in no record.

Both programs get one word: the digest of their order. The list of protected files of `landing-move` is fixed in the row that starts the
program, so nobody who writes orders can choose another one.

Not in it yet: taking a landing back (answered `NOT_KNOWN`), copies to another place, starting builds.

`tests/hands_end_test.c` runs every way of ending for both programs. The keys and the build order in the tests were written by hand from the
form of `lib/fmt/buildask`. `tests/hands_fuzz.c` mixes all records for two projects; programs answer, break off, are refused or print anything;
the clock goes back, forward or cannot be read; the server starts again, also without one project. It holds three sentences: no move that
happened is told "not done"; never two programs of one project; each question gets exactly one answer in the end.
