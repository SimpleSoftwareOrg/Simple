# lib/ds/pickrule

Which account, which program and which model does a run get, and why, or why nothing fits. Pure, whole numbers only, no state,
no clock: `now` is an argument. All rows are arrays of the caller, who gives one row for each account, each vendor and each
goal with a vendor. 0 is no person, no goal and no account.

## The rows

| Row | Meaning |
|---|---|
| `pickrule_account` | number (it grows, so the smallest is the oldest), owner, vendor, kind of login, the answer of the pace rule and the reset. `for_own_work`: may work for the factory itself. `of_factory_owner`: its owner is an owner of the factory; if not, it is a login of others |
| `pickrule_loan` | the account is lent to a person (0: everybody) for a goal (0: all) and holds while `now < until_us` |
| `pickrule_binding` | a person bound this goal to this account of this vendor |
| `pickrule_vendor` | the vendor's own program, and what its terms say. Without a row all of it is unknown |
| `pickrule_rung` | for a job, a class and a rung: vendor, program and model (the caller's number for its name). `keeps`: the model keeps or learns from what it reads |

Closed accounts and loans that were taken back are left out by the caller. The pace is `lib/ds/paceline`'s answer, value for
value. An account with several windows, or without a free place, gets the pace that refuses and the reset that ends it, if
there is one.

## The choice: `pickrule_choose`

1. Only rows of the wished job, class and rung, in their order. An unknown class is hard. Another rung is never taken, for a
   plain class neither: its lower rung is the one that failed twice.
2. **One account of the row's vendor is in question** (rule agents-R3): the one bound to the goal, otherwise the oldest of the
   person, otherwise the oldest lent one. For own work: the bound one, otherwise the oldest that is marked for it, whoever owns
   it.
3. That account passes all checks below and is taken, or it is refused with the first reason that holds.
4. Refused by the pace, it is replaced by another account of the vendor only when the vendor's rule is
   `PICKRULE_CHANGE_BY_ITSELF`: the own ones by age, then the lent ones. A refusal by a rule is never got round so.

The account in question does not depend on the allowed kinds of login. When a question allows only keys, a goal bound
to a plan is refused with `LOGIN_KIND`, also when the person has a key of the same vendor. When both kinds are allowed, a key
can follow a plan by step 4: the pace refused the plan and the rule is `PICKRULE_CHANGE_BY_ITSELF`.

| Refused with | When |
|---|---|
| `NO_ACCOUNT` | the person has none of this vendor. The account number is 0: that others have one is not said |
| `BOUND_GONE` | the bound account is not among the rows of this vendor |
| `NOT_YOURS`, `NOT_FOR_OWN_WORK` | the bound account belongs to somebody else and is not lent, or is not marked (rule agents-R2) |
| `LOAN_OVER`, `LOAN_OTHER_GOAL` | there was a loan, but it ran out or is for another goal |
| `LOGIN_KIND` | the question does not allow a plan, or a key. An unknown kind is not allowed |
| `LOGIN_OF_OTHERS` | a login of others, and the vendor does not clearly allow it on a server |
| `PROGRAM_OF_OTHERS` | a plan outside of the vendor's own program |
| `PUBLIC_CODE` | the code is not private, and the vendor does not clearly allow public code |
| `PRIVATE_CODE` | the code is not public, and the model does not clearly keep nothing |
| `STOPPED`, `LIMITED`, `TOO_FAST`, `NO_ROOM`, `NOT_MEASURED` | the pace says no, or says nothing |

`PICKRULE_UNKNOWN` and any value outside of a list count as no. Code of an unknown kind must pass both checks.

| Answer | When |
|---|---|
| `TOOK_BOUND`, `TOOK_OLDEST`, `TOOK_NEIGHBOUR` | account, program and model are chosen |
| `WAITS` | at least one account was refused only by the pace. `again_us` is the earliest reset ahead of those that are limited, too fast or without room; `again_known` is false when there is none |
| `NOTHING_FITS` | rules refused everything; time does not help |
| `NO_RUNG` | no row for this job, class and rung |
| `NOBODY_ASKS` | no person or no goal, also for own work |

`refused` names the first 16 refusals with row and reason, also when an account was chosen; `refused_more` counts the others.
An account that stands behind two rows is named twice.

## The proposal: `pickrule_propose`

For a new goal: the person's own account of this vendor with the most room (goal less forecast at the reset); the older one at
the same room. It changes no row. Only a binding, made by a person's yes, changes the choice. Accounts without a forecast and
lent accounts are not compared. With fewer than two to compare there is no proposal, and none with
`PICKRULE_CHANGE_NEVER` or a value outside of the list. An unknown rule allows it, since a person decides.

## Tests

| Test | Covers |
|---|---|
| `pickrule_accounts_test` | rules agents-R2 and agents-R3: whose account, loans, bindings, own work, neighbours |
| `pickrule_reasons_test` | logins, vendor rules, code, pace, each with its reason; unknown is no |
| `pickrule_order_test` | rows and rungs, the wait, the 16 refusals |
| `pickrule_propose_test` | the proposal, and that it changes nothing |
| `pickrule_fuzz` | small random rows; the choice is compared with a second computation, the time with the refusals |
