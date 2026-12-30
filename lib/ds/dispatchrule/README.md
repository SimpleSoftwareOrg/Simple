# lib/ds/dispatchrule

Which events a program may answer without the lead, and how. Pure, whole numbers only, no state, no clock, no text. It only
names the answer; doing it is the caller's work.

`dispatchrule_decide(table, event)` gives an answer and the number of the rule, which is its place in the table, from 1.

| Answer | Meaning |
|---|---|
| next step | start the next step of this item |
| wake | let go who waits for this |
| repeat | start the same step once more |
| tell | pass it on to whom it concerns |
| lead | leave it to the lead; the rule is 0 |

**The lead gets** every event that fits no rule, that fits two or more (also when these agree), or that touches money, rights,
deleting or people from outside. The last is looked at before the rules, so no row can take it away. An event that does not say what it
touches (0) goes to the lead too. So does everything when a table has more than 32 rows.

## The event

| Field | Values |
|---|---|
| `what` | run, check, landing, asked, answered, limit (of an account), place (on a machine), interface, other |
| `state` | done; failed: by the work itself; lost: stopped from outside, the first time; lost again |
| `item` | number of the piece of work, 0 without one |
| `job` | the job of the run it is about (`crewrole_job`), 0 without one |
| `open` | something of this item is still open, or somebody waits for this event |
| `touches` | nothing, money, rights, deleting, outside. Of several, name any |

For a limit, a place and an interface "done" means: can be used again, is free, has changed. For a reader "done" means that it found
nothing wrong; findings are "failed". The caller counts the losses. Only the caller can know what an event touches.

## The first table: `dispatchrule_first_table`

First values, not yet proven on recorded days. `tools/crew/dispatch` compares them with what a lead did.

| Rule | What | State | Job | Item | Open | Answer |
|--:|---|---|---|---|---|---|
| 1 | run | done | coder | yes | no | next step |
| 2 | run | done | reader | yes | no | next step |
| 3 | check | done | coder, investigator | yes | no | next step |
| 4 | run | lost | every job but lead and answerer | yes | either | repeat |
| 5 | check | lost | coder, investigator | yes | either | repeat |
| 6 | landing | lost | coder, investigator | yes | either | repeat |
| 7 | landing | done | coder, investigator | yes | yes | wake |
| 8 | landing | done | coder, investigator | yes | no | tell |
| 9 | answered | done | every job | either | yes | wake |
| 10 | limit | done | none | no | yes | wake |
| 11 | place | done | every job or none | either | yes | wake |
| 12 | interface | done | coder, investigator | yes | either | tell |

What failed or was lost again always goes to the lead. A run that is repeated uses the account a second time, so it happens once.

A new rule goes to the end. A rule that is dropped stays as an empty row, so that no number changes its meaning: a row whose kind, state, jobs,
item or open is 0 fits nothing. `dispatchrule_fits` tells whether an event meets the conditions of one row; it does not look at `touches`.

## Tests

| Test | Covers |
|---|---|
| `dispatchrule_test` | no rule, two and three rules; money, rights, deleting and outside for each rule of the table; 32 and 33 rows; empty rows |
| `dispatchrule_rows_test` | every possible event against the table above; no event fits two rows |
| `dispatchrule_fuzz` | any table and any event, compared with a second computation |
