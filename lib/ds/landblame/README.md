# lib/ds/landblame

Whose fault a red check is in a stack of changes, or the one run that would tell. A pure function without a state: the
same question gives the same answer. It runs nothing and chooses no machine.

`landblame_next` is asked about one check. `landblame_question` holds:

| Part | Content |
|---|---|
| `steps`, `count` | 1 to 17 trees in order: step 0 is main alone, each further step the stack up to one change that touches the check, the last one the full stack |
| `alone`, `alone_step` | the figures of main plus only the change of that step |
| `machines` | how many machines can be used, at least 1 |
| `needed_reds` | how many reds count, 3 to 8 |

The three figures of a tree (`landblame_seen`) are its reds, the machines that said red, and whether there is a green. A
change touches a check when the key of the check differs from the key one step before; the caller leaves the others out.

| Answer | Meaning |
|---|---|
| `LANDBLAME_RUN_STEP` | run the check once more on the stack up to `step` |
| `LANDBLAME_RUN_ALONE` | run it once more on main plus only the change of `step` |
| `LANDBLAME_CHANGE` | the change of `step` is at fault |
| `LANDBLAME_TOGETHER` | the change of `step` is red only together with the one of the step before it |
| `LANDBLAME_UNSTEADY` | the full stack was green: nobody is blamed |
| `LANDBLAME_MAIN` | main alone is red: no change is blamed |
| `LANDBLAME_NO_QUESTION` | a figure is outside the limits above |

- **Red** is a tree with the needed reds, from 2 machines if 2 or more can be used, and no green. One green makes it green.
- **Order.** The full stack, then main alone, then halving between them for a green step directly followed by a red one,
  then the change of that red step alone. Step 1 is already main plus this change alone.
- **`other_machine`** is set when the run helps only on a machine that did not say red on this tree yet. A caller who
  obeys it needs at most 7 trees: 21 runs with 3 needed reds, 56 with 8.
- **Limit.** An input of the check that its key does not hold looks like an unsteady check. And a check that is red in
  most runs can blame a wrong change; more needed reds make that rarer.

`tests/landblame_test.c` has each verdict with the runs that lead to it, `tests/landblame_random_test.c` 10,000 random
stacks against a plain computation and 10,000 with unsteady answers, `tests/landblame_fuzz.c` any figures.
