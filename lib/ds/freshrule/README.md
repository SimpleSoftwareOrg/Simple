# lib/ds/freshrule

Each night the version *good* is built from nothing. One target that comes out otherwise than its stored answer takes back
every stored answer of that engine and image since the last night that was the same, unless a repeat shows that the test is
only unsteady. Pure, no clock. It starts no build. The caller owns the lists and the result (6 KB, never on the stack).

`freshrule_judge(past, night, result)` holds the fresh build against the stored answers, target by target.

| Verdict | When | The caller |
|---|---|---|
| `NOT_DONE` | the fresh verdict is neither green nor red; tree, engine or image of the two sides differ; no difference, but a target has a result on one side only; nothing was compared | writes it down; `loud` from the second night in a row on |
| `SAME` | at least one target, each with a result on both sides, all equal | nothing |
| `ASK_AGAIN` | a difference that no repeat has cleared yet, and fewer than 3 runs. Nothing is settled | builds the targets with `unsteady` false once more, fresh, on another machine, and judges again |
| `UNSTEADY` | every different target gave its stored result in at least one run | opens one item: this test is unsteady, or an input is missing. Withdraws nothing |
| `DIFFERS` | a different target kept away from its stored result in 3 runs, or more than 256 targets differ | withdraws the row of `freshrule_concerned` and names the differences with `unsteady` false |

- **A difference** is a target with a result on both sides that are not equal, in either direction. It counts more than a gap.
  More than 256 are not repeated, and only the first 256 are listed.
- **In doubt** are all answers of this engine and image from the number `doubt.from` on: the one after `trusted`, but never
  above `oldest_answer`. So the answer that was just shown to be wrong is always among them, also when it was the same last
  night. With another engine or image in `past`, `trusted` counts as 0.
- **`next`** is the past of the next night. Only `SAME` moves `trusted`, to `oldest_answer`, and never back while engine and
  image stay. `ASK_AGAIN` changes nothing, `NOT_DONE` counts one more night, the others set that count to 0.
- `doubt` is all zero for every verdict but `DIFFERS`, and `freshrule_concerned` then gives an empty row.

What the caller gives:

- Both lists in rising order of `target`, each target once. Results of several parts or modes are one row, red when one of
  them is red. A list out of order can give gaps or false differences.
- `oldest_answer`: the smallest number among the answers in `stored`. Answers are numbered from 1 as they are made; 0 means
  "not known" and puts everything in doubt.
- `runs`: the repeats, targets in any order. A repeat that gave nothing is an empty list and counts as one of the three.
- `past`: zeros at first, then always `next` of the night before; it may be given from the result that is written.
- For `DIFFERS` all stored answers that count at this moment, in any order, to `freshrule_concerned`. `first` and `last` of
  its row stand in the event `buildwork.withdrawn`. The fresh answer may lie in the row too.

More is withdrawn than needed. That costs machine time, and nobody has to keep a list of targets for each answer.

What it cannot see: a fault that is in the fresh build too, such as a wrong image; a wrong stored answer to another question
than that for *good*; a test that is unsteady and also broken, when a repeat happens to give the stored result.

**The caller asks for the same modes.** The fresh question may differ from the stored one only in "no store". A target that
only one side asked for is a gap, and gaps are never `SAME`. But other modes are not seen: a target is one row whatever modes
were built, and only tree, engine and image are compared. A fresh build in release only, held against answers in release and
sanitizer, can come out `SAME` and move `trusted` on, and a later withdrawal then begins too late. The same holds for the
repeats: one with fewer modes can clear a real difference.

`tests/freshrule_compare_test.c` covers differences and gaps, `tests/freshrule_repeat_test.c` the repeats and the count of
nights, `tests/freshrule_doubt_test.c` what is withdrawn, `tests/freshrule_month_test.c` 100 invented months with planted
faults. `tests/freshrule_fuzz.c` holds sums, marks, verdict and row against a second plain computation.
