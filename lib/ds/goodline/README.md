# lib/ds/goodline

The second line, which follows the newest landing: the last landing whose whole software was green, and what stands in the
way of the next one. The state is a fold over facts: the same facts give the same bytes again. Pure, no clock. The caller
owns the state (one `goodline`, about 26 KB), all zero is the empty line. The caller may read landings and marks.

`goodline_apply` enters one fact. A fact that does not fit changes no byte and gets a named refusal. The fields a kind does
not name are not read; the list of reds is read during the call and not kept.

| Fact | Fields | Effect | Refused |
|---|---|---|---|
| landed | landing, time, tree, repair | remembers the landing; the 257th pushes out the oldest | not the number after the last one; the first may be any but 0 |
| build started | landing | one whole build runs | one runs already, landing unknown or built, too far ahead |
| build ended | landing, reds | see below; no reds is green in whole | not the running build, landing pushed out meanwhile |
| build lost | landing | it ended without an answer; the landing can be built again | not the running build |
| check marked | check, landing | the landing at fault, see R14 | no open question, landing outside the span |
| mark gone | check, landing | the check was green on this tree again | no mark, landing unknown, no newer green |
| red cleared | check, landing, since, green alone | see R39 | not red on this tree, no green alone, a marked red |
| withdrawn | landing | the answer of this landing no longer counts | landing unknown, no answer there |

- **R13** `good` moves only to a landing whose exact tree was green in whole, and only forward. `good_tree` is that tree.
- **R39** Green in whole means that each check was green at least once on exactly this tree. A red cleared with `since` 0
  (unsteady before, and green alone on the same tree) does not hold `good`. An owed red holds it, asks nothing and cannot be
  cleared. With `since` the check is unsteady only since that landing: the landing is marked, and no green of a whole build
  from there on counts for this check until the caller says that the mark is gone.
- **Questions.** A newly red check is asked about. `goodline_span_of` gives the landings for `landblame`: the last step is the
  red tree, step 0 the last older tree on which the check was green, at most 17 steps. A tree is such a green one when its
  answer counts and holds no red of exactly this check, also none that is owed or that never had or no longer has a mark; or
  when the mark of this check went there. Reds of other checks do not matter. When there is no such tree in the last 16
  landings, step 0 is the landing 16 before the red one, or the oldest known one after it, green or not: `landblame` runs
  step 0 before it blames anybody. Each check has its own span. A red on a landing older than the newest answer, of a check
  without a mark, is no question; it only holds its own landing.
- **A withdrawn answer** is neither red nor green for a question. When it was the red tree or step 0, the question moves to
  the first red after the last green tree that is not owed, or it ends when there is none. The same happens when step 0
  itself is built red. A mark stays, because `landblame` needed runs of its own for it.
- **R14** The caller enters the landing of the step that `landblame` names, also for "main is red" (step 0). When that is the
  older tree itself, the mark has no landing (`fault` 0): something outside changed, or an old fault woke up. Landing 0 in
  the fact means the same. After the first build of all there is no older tree, so nobody is blamed.
- **End of a mark.** A whole build of the last red landing or a later one that is green for the check, or `mark gone` with a
  landing after the last red one. For a mark without a landing or an unsteady one the last red landing itself will do.
- **`goodline_next_build(line)`** gives the landing for the next whole build, 0 for none: first `good` itself when it is in
  doubt, then the landing just before the first fault, then the newest one, but at most 16 after the last one built. The
  first build of all is the newest landing.
- **Doubt.** When the answer under `good` is withdrawn, `good` stays, is `doubted` and does not move. A green whole build of
  `good` or a later landing that started after the withdrawal ends it. When `good` was red then and the newest landing was
  built before, that is the build of the next landing.
- **`goodline_look(line, limits, now_s)`** gives `good`, the doubt, how many landings it is behind, since when, and
  `only_repairs`: from `limits.landings` landings or `limits.seconds` seconds on. Start values are 64 and 14,400. The time
  counts from the first landing after `good`. A clock before that is not late.

Limits: 256 landings and 16 checks with a question or a mark. A 17th red check holds `good` too, but has no question until a
later build finds a free place. 256 different checks that are red without a mark (owed, a 17th one, or the mark ended later) are
known by name, over all remembered landings together. A landing with one more is no green tree for any check, so a span can
begin too early. If nothing was built for so long that the landing 16 further is forgotten, the oldest known one is next. A
`good` that is forgotten keeps its number and tree.

What it cannot see: a second fault in a check that is marked already. The landing where a mark went, when it was not built
itself, is forgotten with the next whole build that is green for the check, also when that answer is withdrawn later. When a
check that was owed is red for a new reason, the span begins before the agreed break, so `landblame` can name the break
itself. And when no green tree is known in the last 16 landings, a fault before step 0 gets a mark without a landing.

The check of single folders, running builds, taking back a change, moving a branch: not here.

`tests/goodline_test.c` covers R13 and R39, `tests/goodline_mark_test.c` questions and marks, `tests/goodline_doubt_test.c`
withdrawn answers, `tests/goodline_limits_test.c` and `tests/goodline_refusal_test.c` limits and refusals.
`tests/goodline_random_test.c` plants one fault in each of 1,000 random rows and lets `landblame` find it, once more with
wrong answers that are withdrawn later.
`tests/goodline_fuzz.c` enters random facts: a refused fact changes no byte, `good` moves only when the history of the facts
allows it, a new question begins at the last green tree of that history, and the accepted facts give the same bytes again.
