# lib/ds/landshake

Was a check unsteady before, or only since this change? A pure function without a state: the same question gives the
same answer. It runs nothing, chooses no machine and opens no task. Asked after `lib/ds/landblame` said
`LANDBLAME_UNSTEADY`. `landshake_next` takes a `landshake_question`:

| Field | Meaning |
|---|---|
| `change` | reds and greens on the tree with the change; the red that opened the question is one of them |
| `ahead` | reds and greens on the tree ahead of it, the same without this change |
| `run_ms` | how long one run takes, 0 when not known; the same figure for one whole question |
| `unsteady_before` | the check was red and green on one tree without this change: one that was latest, or the tree ahead |
| `touched` | the change touches the check: its key differs from the one on the tree ahead |

The first line that fits is the answer. The four counts stand in every answer.

| When | Answer | What the caller does |
|---|---|---|
| no red or no green with the change | `LANDSHAKE_NO_QUESTION` | nothing: a steady red is never cleared here |
| unsteady before, or not touched | `LANDSHAKE_OLD` | the change keeps its place; a task is opened for the check |
| a red and a green ahead, in any order | `LANDSHAKE_OLD` | the same |
| 3 reds ahead and no green | `LANDSHAKE_RED_AHEAD` | the change waits; it is not blamed |
| 60 greens ahead and no red; 20 when one run takes more than 10,000 ms | `LANDSHAKE_NEW_HERE` | the change goes back with the four counts |
| else | `LANDSHAKE_RUN_AHEAD` | runs the check once more on the tree ahead, counts it in `ahead`, asks again |

- **How often it is wrong.** An old unsteady check that nobody has noticed yet is still taken for a new one in so many of
  100 cases:

| The check is red in | with 60 greens | with 20 greens |
|---|---:|---:|
| 3 of 19 runs | 0 | 3 |
| 1 of 10 | 0.2 | 12 |
| 1 of 20 | 5 | 36 |
| 1 of 50 | 30 | 67 |

- **So a rare one stays a guess.** `LANDSHAKE_NEW_HERE` means "unsteady since this change, by these counts", never "your
  fault".
- **`landbook_unsteady` alone is not `unsteady_before`.** It says yes for red and green on any tree in the book, also on
  this one and on trees of changes that were sent back. A second version with the same fault would then land as an old one.
  `landbook_look` with the key of the tree ahead tells it for that tree. For older trees the caller must know which were latest.
- **The caller counts the greens itself.** `lib/ds/landbook` keeps the machines that said green, not how many greens came.
- **When it is not known, `unsteady_before` is false.** That costs up to 60 runs, and an old check can still send the
  change back, as often as the table says: seldom when it is often red, more often when it is rarely red. A wrong true
  lets a new fault land.
- **At most 60 runs ahead**, 20 for a slow check. After a green the first red ends the question. When a red comes first,
  up to two more runs decide between old and red ahead.

`tests/landshake_test.c` has each answer at its edges, `tests/landshake_random_test.c` the most runs and the shares above
with 100,000 invented checks each, `tests/landshake_fuzz.c` any figures against a plain computation and whole questions.
