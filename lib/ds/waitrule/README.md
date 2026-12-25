# lib/ds/waitrule

How long the call of a waiting agent is held, so that waiting costs almost nothing. Pure: no state, no clock, no socket. All times
are whole seconds.

An agent's program keeps its context warm for a while after each call. A call that returns in time costs a cheap read of the
context; a later one loads all of it anew. Many programs also end a command after 10 minutes.

The caller asks `waitrule_ask` when a call begins and again when `hold_s` is over. When the thing happens that the agent waits for,
it answers at once and does not ask. The first row that fits counts:

| Answer | When | The caller |
|---|---|---|
| `REST` | the session can go on later, and more than 30 minutes are left | ends the run as resting; what happens later starts it again |
| `HOLD` | the call is younger than the warm time less 30 s, and than 9 minutes | keeps the call open and asks again after `hold_s` |
| `REST` | the session can go on later, the warm time is at most 5 minutes, and three "still waiting" were given in a row | as above |
| `STILL` | else | answers "still waiting, call again" and counts it in `stills` |

| Input | Means |
|---|---|
| `warm_s` | how long the program keeps its context warm after a call; 0: not known |
| `held_s` | how long this call is held already; 0 when it begins |
| `waited_s` | how long the agent waits for this thing, over all calls, this one included |
| `expected_s` | how long the whole wait lasts, counted from the same moment as `waited_s`; 0: not known |
| `stills` | how many "still waiting" it got in a row for this thing before this call |
| `can_go_on` | its session can be started again later |

- A warm time that is not known, or is less than twice the margin (under one minute), counts as 5 minutes. So the rule does not try
  to keep a context warm that lasts less than a minute: it is cold when the call returns.
- A wait whose length is not known, or that took longer than expected, rests only by counting. With a warm time above 5 minutes it
  never rests by counting.
- A session that cannot go on is never sent to rest.
- `hold_s` is 0 unless the answer is `HOLD`.
- `waitrule_usual` gives the numbers above; each can be set. With any numbers a call is held for at least 1 s.

`waitrule_test` covers each row and its edges. `waitrule_fuzz` compares any numbers with a second computation; with the usual
numbers no call is held longer than 9 minutes.
