# lib/view/acttable

Who may do an action, who may answer a question, and whether a new touch of the passkey comes first. Pure: no state, no clock.
An application writes one `acttable_row` for each of its actions. The kinds of act are the `ACTS_*` of `lib/mod/acts/catalog`.

| Field of a row | What |
|---|---|
| `name`, `event` | the name of the action, and the number of its request event, not 0 |
| `who` | a set: `SIGNED_IN` any person, `WHOSE` the person it belongs to, `OWNER`, `TEAM` a person of the team of this project, `AGENT`, `MACHINE` |
| `level` | `NORMAL`, `TOUCH`, `BY_REACH` |
| `question` | the kind of question it belongs to, or none |
| `act` | the kind of act the touch is for: always with `TOUCH`; with `BY_REACH` it is `ACTS_NEW_VERSION`, for the step to all users; else 0 |
| `kept` | whether an event about it is kept. Nothing here reads it |

## Asking

`acttable_may(acttable_find(table, name), asker, facts)` answers yes, *touch first* with the kind of act, or no with a reason. The
table is asked where the request arrives: a button on a screen gives no right.

- **The caller fills in** `asker` and `facts` from its own records, never from the request. `kind` is an `ACTS_ASKER_*`; `token` says that it
  came with a token, and then it is an agent, whoever the token names. `whose` 0 is nobody.
- An owner is in every team. Being an owner, in the team or the person it belongs to counts for a person only.
- **No** is the answer for: no row, a row that `acttable_ok` would refuse, an unknown kind of asker, a person without a number, and
  `BY_REACH` with an unknown reach.
- `ACTTABLE_NOT_OF_THIS_TEAM` is the reason for every known person who is refused where the team may, also when the row names `WHOSE` or
  `OWNER` beside it. A page leaves the button out then. An agent or a machine that is refused gets `ACTTABLE_NOT_FOR_PROGRAMS` instead.

## A change that is live for one person first (R21)

| Action | `who` | `level` | `question` | `act` |
|---|---|---|---|---|
| to more people | `WHOSE`, `OWNER`, `TEAM` | `BY_REACH` | `LIVE_ONLY_FOR_YOU` | `ACTS_NEW_VERSION` |
| to everybody | `TEAM` | `TOUCH` | `VERSION_FOR_ALL` | `ACTS_NEW_VERSION` |
| send back | `WHOSE`, `OWNER`, `TEAM` | `NORMAL` | `LIVE_ONLY_FOR_YOU` | 0 |

`BY_REACH` is a normal yes when the next step reaches one person or a share. When it reaches all users, the answer is the one of *to
everybody*: a touch, and only for the team, so the person it belongs to has to be in it.

## Questions to a person

| Kind of question | Kind of act | Touch | Who may say yes | Standing yes |
|---|---|---|---|---|
| money | 9 | yes | the person whose own key it limits, or an owner | no |
| a version for all users | 1 | yes | any person of the team, an owner too | only when the plan asks for the yes |
| live only for you | none | no | the person the change belongs to, any person of the team, or an owner | no |
| deleting for good | 7 | yes | an owner | no |
| a key, a right or a machine | 2, 3, 4, 5, 10, 11 | yes | an owner | no |
| the same, a new passkey | 6 | yes | only the person it belongs to | no |
| a public text | none | no | an owner | no |
| a fault without its guard | 12 | yes | an owner | no |

- `acttable_rule_at(0)` to `acttable_rule_at(ACTTABLE_RULES - 1)` gives this list: one for each kind of act but 8, one for each question without an act.
- `acttable_question_may(question, act, asker, facts)` answers like `acttable_may`. A pair without a rule is never yes. A yes to *live only for
  you* means *to more people*, so it looks at the reach.
- `acttable_standing_may(question, why)`: may a standing yes stand in for the person? Not when a figure got worse, not when there was too
  little use, and not when the reason is unknown. Giving a standing yes is an act with a touch (kind 8) and belongs to no question.
- `acttable_level_of(act)` is `TOUCH` for each kind of the catalog and `ACTTABLE_NO_LEVEL` for any other number.

## Checking a table

`acttable_ok(table, fault)` is for a test of the application. `fault` names the first bad row and the problem:

| Problem | When |
|---|---|
| `ROWS`, `NAME`, `TWICE`, `EVENT` | a count without rows; no name; a name an earlier row has; event 0 |
| `WHO` | an empty set, or a word that is not known |
| `LEVEL` | an unknown level, or a kind of act with the level normal (R5) |
| `ACT` | a touch for no known kind of act |
| `REACH` | `BY_REACH`, and all users would not be a touch for a new version |
| `PROGRAM` | an agent or a machine in a row with a touch, by reach, or of a question (R9) |
| `QUESTION` | the question does not fit the level and the act; a touch without its question, but for kind 8 |
| `RIGHT` | `who` is not exactly the set of the question. For a version for all users that is `TEAM` alone, because an owner is in it |

An agent may ask for an act with a touch: that is a row of its own, normal and without a kind of act. The check cannot see that a row
hides its question: *to more people* written as a plain normal row is taken.

`acttable_covers(table, declared)` gives the first tool or action of a `declare_table` without a row, or `NULL`. An action that names a tool
needs the row of this tool. Retired ones (an empty name) need none.

## Tests

| Test | Covers |
|---|---|
| `acttable_row_test` | each word of `who` against nine askers, missing and unsound rows, unknown askers |
| `acttable_release_test` | the three rows of R21, each asker and each reach |
| `acttable_question_test` | each cell of the table of questions against nine askers, each kind of the catalog, the standing yes |
| `acttable_ok_test` | each problem |
| `acttable_covers_test` | tools, actions, retired ones |
| `acttable_fuzz` | any row, asker and facts against a second model |
