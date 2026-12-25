# lib/view/sight

Who sees what: whole, without content, or not at all. Pure: no state, no clock. Lists, screens and searches ask it before each row, so
that no second rule exists. Rights to act are in `lib/view/acttable`.

`sight_see(table, asker, thing)` gives the answer. `sight_first` is the table to start with:

| `SIGHT_` | Thing | Owner | Member | Agent |
|---|---|---|---|---|
| `WORK` | request, design, review, mockup | whole | own, or shared with them | of its task |
| `VERSION` | running application, released versions | whole | what they may use | whole |
| `ACCOUNT` | accounts and their use | own whole, others without content | own | no |
| `MACHINE` | machines, load, costs | whole | no | without content |
| `PERSON` | people | whole | own row | no |
| `KEY_NAME` | names of keys | whole | no | of its task |
| `CONTENT` | content behind a trace | whole with a reason, else without content | no | without content |
| `REPORT` | one part of the morning report | whole | own work | no |
| `TEAM_DOCUMENT` | document of the class *team* | whole | of own projects | of the project of its task |
| `OWNER_DOCUMENT` | document of the class *owner* | whole | no | no |

- **Without content** means: of an account its name and the share used, of a machine the load only, of a content its shape only.
- **Not at all** means: say exactly what you say for a number that was never given, and do not count the row (R15). For such a number
  `thing` is `NULL`, and the answer is the same. There is no reason in the answer: a reason would tell that the thing exists.
- **An unknown kind or asker sees nothing.** So does an owner or a member without a number (`person` 0). `whose` 0 is nobody.
- **An agent is never the person it works for.** *Own* and *shared* never hold for it. A program with a person's token is an agent.

## The facts

The caller fills in the facts from its own records, never from a request:

| Field | Holds when |
|---|---|
| `whose`, `shared_with` | the number of the person it belongs to, and of those it is shared with. The list may be `NULL` when `shared_count` is 0 |
| `of_task` | it is part of the task of this agent, or the task links to it |
| `of_project` | the person is in the team of the project, or it is the project of the agent's task |
| `may_use` | the person may use this version |
| `with_reason` | the asker gave a reason for this look. Noting the look is the work of the caller, before the content leaves |

## Another table

A table is data: one `sight_row` for each kind, with a cell each for owner, member and agent. A cell holds two sets of `sight_when`,
`whole` and `shape`. One fact of a set is enough, `whole` is asked first, and an empty set never holds. The first row of a kind counts.

## Tests

| Test | Covers |
|---|---|
| `sight_cells_test` | each cell of the table against each fact alone; the wanted answers are written beside it, not taken from it |
| `sight_hidden_test` | hidden is like unknown, a new kind, unknown askers, person 0, agents, lists of others, tables with other rows |
| `sight_fuzz` | any asker and thing against a second computation |
