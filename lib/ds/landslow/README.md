# lib/ds/landslow

When a build takes far too long: how long is too long, and which change it is. Pure functions without a clock. The package
stops nothing, chooses no machine and sets nobody aside. `lib/ds/landrule` asks for a build that was void again, for ever;
the answers here end that.

**The limit.** `landslow_limit(times)` is three times the middle one of the last 32 times, at least 600 and at most 3,600
seconds; with fewer than 5 times it is 3,600. Of an even number the larger of the two middle ones counts. An answer that
has not come exactly at the limit is late.

- The caller holds one `landslow_times` for each use (`latest`, `good`, `one`). All zero is an empty row, and only
  `landslow_add` writes into it.
- Only builds that came to an end count, green or red. Not one that was stopped, not one whose machine failed.

**The question.** `landslow_next(question)` says what to do next about one stack.

| Part | Content |
|---|---|
| `steps`, `count` | 1 to 17 trees in order: step 0 is latest alone, step N the stack up to its N-th change, the last one the full stack |
| `alone`, `alone_step` | the figures of latest plus only the change of that step |
| `late`, `in_time` | how many answers of this tree were late; whether one came in time, green or red. In time wins |
| `took_s` | the time of the answer in time; without one, how long the longest late one ran until it was stopped |

| Answer | Meaning |
|---|---|
| `LANDSLOW_NO_QUESTION` | `count` is 0 or above 17, or nothing is known about the full stack |
| `LANDSLOW_ASK_ELSEWHERE` | the full stack was late once: ask it again on another machine |
| `LANDSLOW_ASK_STEP` | build the stack up to `step` |
| `LANDSLOW_ASK_ALONE` | build latest plus only the change of `step`, on a machine that was not late on the stack up to `step` |
| `LANDSLOW_IN_TIME` | the full stack came in time: nobody is slow |
| `LANDSLOW_LATEST_SLOW` | latest alone is late too: no change is at fault |
| `LANDSLOW_SET_ASIDE` | the change of `step` is late in the stack and late alone |
| `LANDSLOW_TOGETHER` | the change of `step` is late in the stack, and alone it was in time. It is set aside as well |

The last two carry the times for the author: `with_s` of this step, `before_s` of the step before, `alone_s` alone.

- **Order.** The full stack twice, latest alone, halving between them, then the change that was found alone, also at step 1.
  At most 8 builds for a stack of 16, the two of the full stack among them.
- **One late answer inside the halving is believed.** So one slow machine can lead to the wrong step. Asked alone on
  another machine, that change is in time and gets `LANDSLOW_TOGETHER`. Asked on the slow one again, it can be late again
  and gets `LANDSLOW_SET_ASIDE` without being slow. The package sees no machines: the caller has to choose another one.
  `LANDSLOW_SET_ASIDE` always stands on at least two late answers.
- **After either of them** the rest is a new stack and a new question, which finds a second slow change.
- **After `LANDSLOW_LATEST_SLOW`** the caller sets the row of times of this use to zero. Else a latest that became slower for
  good is stopped at the old limit each time, and no new time ever enters the row.
- **More memory than declared is no late answer.** A check that was ended because it used more memory than it had declared
  is a red of that check, for `lib/ds/landblame`.

`tests/landslow_limit_test.c` covers the limit at each edge, `tests/landslow_test.c` each answer with the builds that lead
to it, `tests/landslow_fuzz.c` any times and figures against a plain computation, and random stacks to their end.
