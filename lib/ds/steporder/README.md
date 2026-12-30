# lib/ds/steporder

Which step of a build runs next, and which need not run at all. The first red of the changed folder comes early, a step whose
inputs came out as last time does not run, and at the end every step has exactly one end. One thread, no clock, no files.

| Field of a step | Meaning |
|---|---|
| `before_first`, `before_count` | which numbers of `befores` are the steps that must end before it. Steps may share a range, and a number may stand there twice |
| `changed` | its own sources or its command changed since the last build, or its last result was red |
| `earlier` | digest of its result in the last build; all zero: there is none |
| `first` | a test of the changed folder. What it needs is found by the module |
| `expected_ms` | how long it takes; 0 is unknown and counts as 1 |

**`earlier` is all zero also for a step that was `NOT_RUN` or dropped in the last build, or was not part of it.** Its older
result belongs to other inputs: the step would be `SAVED` though it never ran on the new ones.

- **Order.** Of the steps whose inputs are there: first the tests of the changed folder and all they need; then the longer
  chain (its own time and the longest sum of times behind it); then the smaller number.
- **What need not run.** A step runs when it is `changed`, has no `earlier`, or a step before it came out with another digest
  than its `earlier`. Else it is `SAVED` as soon as all before it have ended, and is the same for its followers.
- **`steporder_next`** says `RUN` with a step; `WAIT` when all places are taken or all that is left waits for a running step;
  `OVER` when every step has ended.
- **One word ends a given step:** `ended` (ran, green), `found` (the store had it), `failed` (red), `dropped` (stopped, or the
  machine failed: nobody knows the result). For a step that is not given out now the word is false and changes nothing.
- **After `failed` and `dropped`** all followers, near and far, are `NOT_RUN`. Everything else goes on.
- **`steporder_stop`:** what has not begun is `NOT_RUN`; given steps end by their own word. `stop_at_red` does this at the
  first `failed`. What did not run stands in `memory.rows[step].state`.
- **Counts.** `ran`, `stored` (found or saved), `not_run`, `red`. At `OVER` their sum is the number of steps.
- **Refusals of `steporder_begin`,** in this order: `TOO_MANY` (over 65,536 steps), `NO_PLACE`, `BAD_BEFORE` (`step` says
  which), `NO_ROOM` in `afters`, `CIRCLE` (`step` is the smallest number in a circle or behind one). Then do not use the order.

The caller gives the memory: `rows`, `heap` and `work` with a place for each step, `afters` with one for each pair of steps.
For 65,536 steps that is 2 MB, two times 256 KB, and 4 bytes a pair. The graph must stay as it is while the order is in use.

Simulated time to the first red, for 40 changed folders with 16 places; the red one is the last test of the folder:

| | middle | 9 of 10 |
|---|---|---|
| everything new, steporder | 1,600 ms | 3,671 ms |
| everything new, by name | 6,056 ms | 16,817 ms |
| only what the folder touches, steporder | 542 ms | 1,021 ms |
| only what the folder touches, by name | 1,000 ms | 6,717 ms |

The graph is the real one of 24 December (16,882 steps in one mode; a case takes the part its folder needs, at most 6,138).
**The times of the steps are invented by a rule** (a compile 60 ms and 1 ms for each 50 bytes, a test 100 ms and a little for
each library, a fuzz run 2 s), so only the comparison counts. In 5 of the 40 small cases the order by name was faster.

Not here: starting processes, the store, choosing the steps.

- `tests/steporder_order_test.c`: which step comes next, and the places.
- `tests/steporder_end_test.c`: the words, what is saved, what does not run, the counts.
- `tests/steporder_limits_test.c`: the refusals, no step, the longest chain.
- `tests/steporder_random_test.c`: 10,000 random graphs with failures and stops, compared with a plain model at each step.
- `tests/steporder_fuzz.c`: the same with free graphs, circles and bad numbers too.
