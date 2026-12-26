# lib/ds/checkrule

When a check may run seldom on an edit, and when it must come back. Pure, whole numbers only, no state, no clock. It speaks of
runs on an edit only: before a version counts as good, every check that is not removed runs.

`checkrule_next(figures, facts, limits)` answers with a state, its share in thousandths of the edits, a reason, and `moves`:
true for a new state, false for "stay". `CHECKRULE_QUIET` is the reason for becoming and for staying drawn.
`checkrule_usual()` gives the start values of all limits.

| From | To | When | Rule |
|---|---|---|---|
| `TRIAL` | `ALWAYS` | 30 reds with a known end or 30 days, and at most one false alarm in 10 reds | R12 |
| `ALWAYS` | `DRAWN` | it earned it, see R4 | R2, R3, R4 |
| `DRAWN` | `ALWAYS` | a slip, a protected group, or a share that is refused | R6, R2 |
| `TRIAL`, `ALWAYS`, `DRAWN` | `REMOVED` | the number of a yes and the number of a proof are there | R7 |
| unknown | `ALWAYS` | at once | |

- **R2** A check in a protected group is never drawn; one that is drawn comes back. Every group but `CHECKRULE_NO_GROUP` is
  protected, also an unknown one and the 0 of a field nobody filled in.
- **R3** The stages are record, repair, add, switch. Only in switch does a check become drawn. In record, and in an unknown stage,
  nothing is removed either; a yes with its proof works from repair on. `checkrule_stage_may_follow(stage, asked, days, limits)`
  says whether a stage may end: only when somebody asks for the next one, and record only after 30 days. There is no way back.
- **R4** Always to drawn needs all of: 300 runs of this version, 30 days, a chance of a catch of at most 1%, an average wait of 1
  second or more over the runs whose wait is known (without one it does not hold), and fewer than two such moves in the last 7 days. A move of day 1 counts until day 7 and no longer on day 8.
- **R4, looks** It is looked at only when the runs reach 300, 600, 1,200, and then every 1,200. Totals come in steps, so a look
  happens when one of these numbers lies after `asked_runs` and not after `runs`. A look that says no, also because the week is
  full, is over: the next one is at the next number.
- **R6** One miss, or one red in a drawn run or before good: back to always at once, in every stage and in a full week. It goes
  before a yes with proof. Then runs count from `back_runs`, so 300 new ones are needed. A slip of a check that is not drawn
  changes nothing.
- **R7** A check that was never red is not removed for that. Without yes and proof the other rules go on as if neither was there.
  With both, a protected check can be removed too. A removed check stays removed.
- **R12** An unsteady red (green later on the same tree) counts as a false alarm here. A trial that is not good enough stays a
  trial; from day 60 on the reason is `CHECKRULE_LOOK_AT_IT`.
- **The share.** Drawn carries `start_share` (100: one edit in ten), always and trial 1,000, removed 0. A `start_share` of 0 or
  over 1,000 is refused: no check becomes drawn, and a drawn one comes back.

## What the caller gives

- `runs`, `wait_timed` (the runs whose wait is known), `wait_ms` (the sum of these waits), `catches`, `false_alarms`, `unsteady`: totals of this version. `first_day`: the day it
  began. Days are numbers of the same calendar; without a run no day counts. `chance` is in millionths. 0 counts as not
  known, and a check whose chance is not known does not become rare.
- `asked_runs`: the runs when this function was asked last. A caller that always gives 0 gets a look each time.
  When the totals start again (another version, a new way of counting), it starts at 0 again.
- `back_runs`: the runs at the last return to always.
- `moves`: the days of the last moves to drawn, over all checks, at least all of the last 7 days. After each such answer the
  caller adds the move before it asks for the next check. A later day than `today` counts. `NULL` is fine when `move_count` is 0.
- `misses`, `reds_drawn`, `reds_before_good`: only those since the check became drawn.
- **A new version of a drawn check stays drawn here.** The function cannot see that the version changed. A caller that wants the
  300 runs again makes it `ALWAYS` itself.

The numbers of states, stages, groups and reasons are for permanent events and never change. 0 is never a valid one.

## Tests

`checkrule_rare_test`: R2, R3, R4. `checkrule_back_test`: R6, R7 and the share. `checkrule_trial_test`: R12 and the order of the
stages. A test of a rule has its number in front of its name. `checkrule_fuzz` compares each answer with a second plain computation.
