# lib/ds/checkpick

Which checks run for one edit, and why. Pure: no state, no clock, no random numbers of its own. The states and shares come from
`lib/ds/checkrule`. It speaks of runs on an edit only: before a version counts as good, every check that is not removed runs.

`checkpick_choose(question, answer)` takes up to 4,096 checks that the edit touches, a budget in milliseconds and a random
number. It puts every row into `picks` with a reason: first the `picked` ones in the order to run, then the `left_out` ones.

| Reason | Which check | Runs |
|---|---|---|
| `ALWAYS` | state always, protected, or a state that is not known | over any budget |
| `DRAWN` | state drawn, and the draw took it | over any budget |
| `TRIAL` | state trial, and there was room for it | after all of the above |
| `NOT_DRAWN` | state drawn, and the draw did not take it | no |
| `NO_ROOM` | state trial, no room in the budget or its time is not known | no |
| `REMOVED` | state removed, also when it is protected: a yes and a proof stand behind that | no |

- **R8, the draw.** A drawn check runs when `mix(mix(random + 0x9e3779b97f4a7c15) + number) % 1000 < share`. `mix` is the last
  step of splitmix64. So the same number gives the same picks, and anybody can work them out again. The mix keeps no secret:
  nobody can know the picks before only because the caller draws a fresh number for each edit, after the edit is known.
- **The share** is in thousandths. 0 never runs, 1,000 or more always runs. No other check changes a draw.
- **The budget.** `over_budget` is true when the checks that must run, drawn ones included, take longer than the budget. They
  still run. A budget that is used up exactly is not over.
- **Trials** are tried in their order. One that does not fit is left out, and a smaller one after it may still fit.
- **The order.** Highest `chance / expected_ms` first, equal ones by number, then by row. Trials come after all other picks.
- `chance` is the chance of a catch in millionths, as in `checkrule`. 0 is not known and counts as 1,000,000, and so does a
  larger figure.
- An `expected_ms` of 0 is not known: the check goes to the end of its part, by number, and adds nothing to `expected_ms` of the
  answer. With such a check among those that must run, `over_budget` can be false and the run still take longer.
- **More than 4,096 checks:** the function returns false and picks nothing. The caller then runs everything.

An answer takes 32,792 bytes and belongs to the caller.

## Tests

`checkpick_draw_test`: R8 and the share. `checkpick_budget_test`: what runs over the budget, trials, both ends of the table.
`checkpick_order_test`: the order, figures that are not known, 4,096 rows. `checkpick_fuzz` compares each answer with a second
plain computation.
