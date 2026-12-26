# lib/ds/relguard

The rules that stop a new version while the old one still runs beside it. Pure: facts go in, each with the time `now_ns` of a
clock that never goes back, and an answer comes out. The same facts give the same answers. The caller owns the memory (about
50 KB for one `relguard`), measures, compares, and does what the answer says.

**The guard can only do less.** Its words are `GO_ON`, `HOLD` and `STOP`; none gives a version more users. After a stop every
further fact gives the same stop, until the caller begins a new guard.

## The reasons

| Reason | Fact | Stops when | Value and limit |
|---|---|---|---|
| `DIFFERENT` | `relguard_compared` with `OUTSIDE` or an unknown verdict | the first one | count |
| `MISSING` | `relguard_compared` with `UNCHANGED`: a declared change should show and did not | the 20th, and none was `CHANGED` | count |
| `DIED` | `relguard_died` | at once | 1 and 1 |
| `LATE` | `relguard_waited`, side new | one wait is over `relguard_patience_ns`: 50 ms, or 4 times the slowest of the last 1,000 waits of the old version if that is more | ns |
| `SLOW` | `relguard_took` | the middle one of the last 1,000 steps is over 4 times that of the old version, and was so with every step that is in the two windows now; from 200 steps on each side | ns |
| `WORSE` | `relguard_count` | 200 answers on each side, 5 cases of the new version, at least twice the rate of the old version, and more than chance explains | cases, and from how many it stops |
| `SILENT` | nothing from the new version | 2 s: `HOLD`; 10 s: stop | ns |
| `ASKED` | `relguard_asked` | at once | 1 and 1 |

All these numbers are fields of `relguard_rule`; `relguard_usual` gives those of the table. Factors are in parts of 100. A
window has 1 to 1,000 places. Of two middle steps the slower one counts.

- **Speed is only compared with the old version, now.** A disk that becomes slow and fast again makes both slow, but the two
  middle steps do not turn at the same step. So `SLOW` waits until all steps of both windows are from the time of the excess;
  one good comparison in between begins this anew.
- **The steps of both sides must come mixed.** Hand them in as they happen, in turns of a few steps. Which side comes first
  does not matter, and one side may have many more steps when the turns of the other are short: 1,000 and 1 stopped nobody.
  But when both take long turns and the disk changes between them, one side has only slow steps and the other only fast ones,
  and `SLOW` can stop a correct version. Of 60 correct versions, about 100,000 steps each, so many were stopped:

  | Turns, old and new | Disk changes every 500 steps on average | every 100 steps |
  |---|---|---|
  | 50 and 50 | 0 | 3 |
  | 100 and 100 | 0 | 26 |
  | 300 and 300 | 19 | 52 |
  | 1,000 and 1,000 | 59 | 59 |
  | 1,000 and 200 | 3 | 2 |

- **Both windows begin together.** As long as one side has no step, there is nothing to compare, and the guard keeps only the
  last step of the other side. So a long run of the old version before the new one starts neither causes a stop by `SLOW` nor
  delays one, also when the disk became slow in between. For the same reason `SLOW` finds nothing when all old steps are
  handed in first and then all new ones.
- **The price is time.** A version 5 times slower from its first step is stopped after 870 to 880 pairs of steps on average,
  one 100 times slower after 200; one that becomes 5 times slower after 3,000 pairs needs 1,770 more. Each is the average of
  1,000 runs, measured with 0, 300 and 1,000 old steps before the first new one.
- **Waits need an order.** Hand in those of the old version too, also the age of a question it has not answered yet, each time
  before the wait of the new version. With few waits of the old version the guard knows little more than the 50 ms: let it see
  some hundred before the first question to the new one.
- One very slow wait of the old version gives the new one more time for the next 1,000 waits. `late_last` makes that shorter,
  at the price of more false alarms.
- **A sign of life** is any fact of the new version, and `relguard_alive` when there is nothing to report. Facts of the old
  version are none. A sign ends a hold. After 10 s it comes too late, also when nobody asked in between.
- **Facts from outside the app** have one way in: `relguard_asked`. All others the app measures itself.

## Figures by name

A `relguard_row` has name (up to 32 bytes), side, cases and total **since the last row**; rows add up. Up to 16 names.
`relguard_step` begins a step of the release: it clears the figures and takes up to 4 limits from the plan. A named limit
replaces the factor and the 200 answers; the 5 cases and the rule against chance stay. It stops **over** its factor, so a
plan of "at most 1.2" holds at exactly 1.2. With a wrong list (too many, a name twice or empty), or after a stop, it answers
false and changes nothing.

`relguard_counted(name)`: both sides have enough answers in total. That is a fact and no permission.

`relguard_judged` says whether a figure got worse in this step, over all names:

| Fact | When |
|---|---|
| `GOT_WORSE` | one figure has 1.2 times the old rate or more, 5 cases more than the old rate would give, and more than chance explains; or it reached its limit to stop |
| `TOO_FEW` | else, when one figure has under 200 answers on a side (or under its own number, if that is larger), a named one was not counted, there is none at all, or a row was refused |
| `NOT_WORSE` | else |

The first such figure is in the answer: both sums, `counted` and `needed`. A row is refused, and is no sign of life, when it
has no name, more cases than answers, a 17th name, or when a sum would pass 32 bits.

## More than chance explains

`a` cases in `n` answers of the new version, `b` in `m` of the old one. With `d = a*m - b*n` above 0, a figure is worse only
when `d*d > apart * (a+b) * n * m`. `apart` is the square of a number of standard deviations: `worse_apart` is 16 (4 of them),
because it is asked again after each row, and `judged_apart` is 9 (3 of them), because it is asked once. The formula is a
little too strict when errors are many. It is exact in 128 bits; when one total is above 2^31, all four numbers are halved.

## False alarms

Measured with invented numbers, both sides equal, waits with a middle of 4.7 ms:

- 0 in 1,000,000 steps when one wait in 100 is over 19 ms; 3 when one in 100 is over 35 ms (`relguard_quiet_test`). The guard
  had seen 1,000 waits of the old version before. The speed never changes in these two runs.
- With changes of speed, on average every 500 steps between usual and 2 to 100 times slower: again 1,000,000 steps, 2,063
  changes, 0 stops by `SLOW` and **19 by `LATE`**. Just after the disk became slow the guard knows one or two slow waits of the
  old version, and one answer over 4 times of that is enough. A trial with 10,000 changes to 100 times slower gave 1,037 stops
  with one old wait before each new one, 63 with four and 1 with twenty.
- `SLOW` is not made for steps of two kinds, one over 4 times the other, when each kind is about half of all: chance then
  turns the middle. In a trial with 20,000 pairs, 481 of 1,000 correct versions were stopped at 50% slow steps, 139 at 48%
  and 1 at 45%.

### `WORSE` and `GOT_WORSE`

Correct releases, errors equal on both sides, one answer in each row, 1,000 releases for each number. The first number is
the stops, the second how often `relguard_judged` said `GOT_WORSE` at the end:

| Errors | Answers of the new version | it has 10% of all | 50% | 90% |
|---|---|---|---|---|
| 0.1% | 10,000 | 3, 5 | 0, 1 | 0, 0 |
| 0.1% | 100,000 | 3, 8 | 0, 0 | 0, 0 |
| 1% | 10,000 | 5, 7 | 0, 1 | 0, 0 |
| 1% | 100,000 | 5, 5 | 0, 0 | 0, 2 |
| 5% | 10,000 | 0, 0 | 1, 1 | 0, 0 |
| 5% | 100,000 | 0, 0 | 1, 1 | 0, 0 |
| 20% | 10,000 and 100,000 | 0, 0 | 0, 0 | 0, 0 |

- With 10,000 releases at 10% of all answers and 10,000 new answers, 48 were stopped at 0.1% and 38 at 1%.
- A named limit of 1.2 times from 300 answers stopped at most 6 of 1,000 with the new version at 10%, 1 at 50% and
  none at 90%.
- 5 cases and twice the rate without the rule against chance stopped 359 of 1,000 (1% errors, 50%, 10,000 answers). 40 cases
  in place of 5 stopped 8 there, but 262 when the new version had 90%. So the number of cases alone is no cure.
- **The price is time.** Answers of the new version until the stop, against 1% of the old one: the middle one of 1,000
  releases, and in brackets the 95th of 100:

  | New version | it has 10% of all | 50% | 90% |
  |---|---|---|---|
  | 2% | 1,568 (65,753) | 4,293 (over 100,000) | 28,144 (over 100,000) |
  | 3% | 436 (1,239) | 1,495 (2,768) | 10,407 (17,083) |
  | 10% | 200 (200) | 211 (358) | 1,800 (2,376) |
  | every answer an error | 200 | 200 | 1,800 |

  2% is exactly the limit: 42, 68 and 166 of 1,000 were not stopped within 100,000 answers. At 90% the guard waits for 200
  answers of the old version, and these come with 1,800 of the new one.

## Tests

`relguard_stop_test`, `relguard_count_test`, `relguard_chance_test` and `relguard_judged_test` cover each reason at its limit
and one below. `relguard_quiet_test` has the slow disk, also with other orders and shares of the steps and with one side that
began before the other, the million steps, 900 correct releases with 1% errors (1 is stopped) and 300 with 3 times the errors
(all are). `relguard_fuzz` takes any facts and numbers and compares word, reason, the limit of `WORSE` and judgement with a
second plain computation in 128 bits.
