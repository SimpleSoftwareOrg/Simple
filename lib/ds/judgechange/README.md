# lib/ds/judgechange

May a change of the judge land? The judge is four digests: gate, toolchain, policy, and the image of the machine that builds.
Pure: digests, a count and verdicts in, one answer out. It asks for no builds and keeps no state.

**R14.** A change of the judge lands only when no other file changes, the old judge (`before`) is green on the tree of the
change (`changed_tree`), and the new judge (`after`) is green on the whole present main plus this change (`merged_tree`).

`judgechange_look(question)` answers with a state, the digests that differ (`changed`) and what is missing (`missing`):

| State | Meaning |
|---|---|
| `JUDGECHANGE_NO_QUESTION` | a digest of a judge is not known (only zeros); or the judge changes and a tree is not known or there are more than 64 verdicts |
| `JUDGECHANGE_NO_CHANGE` | all four digests stay: an ordinary change. Trees, files and verdicts are not looked at |
| `JUDGECHANGE_LANDS` | nothing is missing |
| `JUDGECHANGE_MISSING` | `missing` names every missing part, not only the first |

| Missing part | Why | What the caller does |
|---|---|---|
| `JUDGECHANGE_OTHER_FILES` | the change touches files that do not belong to the judge | stop: split the change |
| `JUDGECHANGE_ASK_OLD` | no verdict of the old judge on `changed_tree` | ask the old judge |
| `JUDGECHANGE_OLD_IS_RED` | the old judge is red there | stop: asking again does not help |
| `JUDGECHANGE_ASK_NEW` | no verdict of the new judge on `merged_tree` | ask the new judge |
| `JUDGECHANGE_NEW_IS_RED` | the new judge is red there | stop: asking again does not help |

- **`judgechange_changed` alone** answers "must this change stand alone in the line?". A digest that is not known counts as
  changed, also when it is not known on both sides.
- **A verdict counts** only for exactly this tree and exactly these four digests, with green or red, and with at least as many
  checks seen as required, and more than none required. The caller compares `required` with what he asked for: a verdict that
  itself names too small a number is not noticed here.
- **Main moved:** give the new `merged_tree`. The verdict of the new judge on the former one is no longer used. The one of the
  old judge stays as long as the judge of main is the same.
- **One red stays red**, whatever stands before or behind it. Repairs that the new judge asks for land before it, as ordinary
  changes under the old judge.

`tests/judgechange_test.c` covers the digests, the trees and the missing parts, `tests/judgechange_verdict_test.c` what counts as
a verdict, and `tests/judgechange_fuzz.c` compares up to 8 made-up verdicts with a second computation, in both orders.
