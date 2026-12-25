# lib/sim/checksim

A year of invented checks, edits and faults whose truth is known. The rules for real checks decide about it: `lib/ds/checkfigures`,
`checkrule`, `checkpick` and `faultbook`. No clock, no real figures; all of it follows from two numbers.

`checksim_year(sim, plan)` plays 365 days, `checksim_init` and `checksim_day` one after the other. The caller owns the state (1.2 MB). A plan has `seed`
(the world), `draws` (which rare checks run), the limits of `checkrule`, and `everything`: no check is ever rare. The answer is `sim->report`.

## The world

- **2,000 checks** in 100 corners, 20 for each. An edit runs those of its corner. One in 40 is dear (2 to 20 s of waiting), the others take
  20 to 500 ms. One in each corner is in a protected group. All choices of the world are the same for each plan with this `seed`.
- **400 edits a day,** in corners that are busy or quiet. After each 100 every check that is not removed runs: *before good*.
- **Faults.** Each corner has two kinds, seen by up to four checks; an edit makes one with a chance of 0.05 to 0.3%. In ten corners one
  kind is seen by nobody (0.5%). It is found in production after 10 days and goes into the faultbook. 5 days later a check of the corner sees it.
- **Stages.** Record from day 1; repair from day 31: the usual noise ends; add from day 61: 20 new checks on trial, one of them noisy; switch from day 91.
- **Totals reach the rule once a day,** at its end, for the lower number first. A red of a rare check reaches it at once, with the totals up to it.
- What a trial reports counts as seen. A check is noisy before good too. At most one check cries wolf for an edit.

| Planted, the first check of corners 0 to 6 | Wait | In the year with `seed` 1 |
|---|---|---|
| useless, never red | 30 s | rare from day 91 on |
| catches for the first time on day 200 | 10 s | rare from day 91, back on day 200, rare again on day 275 |
| noisy, 2% false alarms | 5 s | rare three times, and back by its own false alarm each time |
| unsteady, 1% | 5 s | once |
| dear and useful, 3% catches | 20 s | never rare |
| dear, group security | 25 s | never rare |
| a new version each week | 5 s | never rare |

## What came out: 20 years, `seed` 1 to 20

| Share of a rare check | Waiting on edits saved | Faults late, of 11,903 | Not found before good | Became rare | Came back | Wrong |
|---|---|---|---|---|---|---|
| everything always | 0 | 0 | 0 | 0 | 0 | 0 |
| 5% | 16.3% (76.6 hours a year) | 20 | 0 | 759 | 86 | 0 |
| **10%** | 15.3% (71.9) | 19 | 0 | 764 | 102 | 0 |
| 20% | 13.4% (63.2) | 18 | 0 | 775 | 122 | 0 |

*Late*: found by a later edit or before good, because every check that sees it was rare and left out on its own edit. *Wrong*: became rare with a true chance of a catch over 1%.
In every row 239 faults were seen by no check and came from production.

Every percentage here is a part of the waiting on edits (471 hours a year with everything always). Runs before good are never left out and are not counted: they take
473 hours more, so 10% saves 7.6% of all waiting.

**The start values of `checkrule` stay.** Share: 5% saves one point more and 20% two points less; the late faults hardly differ, because most faults are seen by more
than one check. So 10% stays. Two moves a week stay because they are a rule (R4), not because the figures ask for it: in 6 years four a week saved 20.4% instead of 14.9%, with the same 5 late
faults and 55 instead of 30 returns. A chance of 2% instead of 1% saved 15.7% with 7 late faults: 1% stays. Fewer than 300 runs change nothing while the first look is at 300.

**What a caller must know**
- `asked_runs` is noted here only when the answer was not `CHECKRULE_NOT_THIS_STAGE`. Else each check that passed 300 runs before the switch has lost its look and waits
  for 600: the useless check would become rare on day 150.
- On the first day of the switch many checks are looked at and two may move. The others wait for their next look.
- False alarms do not stop a check from becoming rare. A noisy one without a catch goes to and fro until somebody repairs it.

## Tests

The names begin with the number of the rule. `checksim_rules_test`: R2, R3, R4, R6, R7, R8, R12. `checksim_many_years_test`: R5 over 20 years, one test for each.
`checksim_year_test`: the same year on a used state, another number, everything always, faults from production, what counts
as waiting and as late. `checksim_fuzz`: the days up to 90 are played once; each input
plays days 91 and 92 on a copy with other limits, other draws and many more faults: none passes good unseen, the sums hold, no week has too many moves.
