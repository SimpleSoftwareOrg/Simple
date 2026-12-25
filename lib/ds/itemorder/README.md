# lib/ds/itemorder

Which waiting piece of work comes next. Pure: it only reads the rows of the caller, has no state and no clock, and looks at
each row once.

| Field | Meaning |
|---|---|
| `number` | the item, unique; 0 is an empty row |
| `tree` | the number of the root of its tree; the root has its own number there |
| `age_ms` | how long it waits |
| `place` | the place a person gave: 1 before 2, and 0 is none |
| `frees` | how many open items wait for it |
| `open_children` | how many of its children are not done |
| `person_level`, `agent_level` | the level set by a person, and by an agent; 0 when not set |
| `stage`, `risk` | building or another step; the risk of the part, 0 is unknown |
| `waits_for_person`, `waits_for_item`, `folders_held` | what it waits for |
| `last_level` | it has no children, open or closed |
| `design_read` | the critics have read the design of its tree, or there is none to read |
| `early` | `itemorder_early` chose it, and the caller wrote that down |

`itemorder_ready` gives the first reason that holds: `NO_ITEM`, `WAITS_FOR_PERSON`, `WAITS_FOR_ITEM`, `FOLDERS_HELD`, and for
building only `CHILDREN_OPEN`, `DESIGN_UNREAD`. Otherwise `READY`. An unknown stage counts as building.

`itemorder_before` compares level, place (none is last), `frees` (more first), age (older first), number (smaller first).
`itemorder_next` gives the first ready row in this order that is not marked in `taken`, or NULL. `taken` has one mark for each
row; NULL means none.

- **What waits holds nobody else.** Rows that are not ready are passed over, whatever their level.
- **A person stands above an agent.** Both levels are kept, and the one of the person counts. An unknown level counts as not
  set; without any level it is usual.
- **A taken row is never given,** and a new order changes nothing about it. An item in now stops nobody; it is only the next.
- **Last level first.** A part with open children is not built.
- **One early part.** `itemorder_early` names the riskiest part of the last level of a tree, unknown risk between low and high.
  It does not look at what the part waits for. The caller asks once, when the design is there, and marks the part `early`. While
  the marked row is there, the answer stays the same. The package cannot see a part that is closed and gone: if the caller
  asked again then, a second one would start. So the caller keeps the answer with the tree.
- **Why not `lib/ds/levelrule`:** there waiting lifts a job by a level. Here a level does not change by itself.

Not here: machines, models, accounts, when a piece starts, stopping work.

`itemorder_ready_test`: reasons, children, the early part. `itemorder_order_test`: the order, waiting and taken rows.
`itemorder_random_test`: random rows in two orders; the time of 4,096 rows. `itemorder_fuzz`: a second plain computation.
