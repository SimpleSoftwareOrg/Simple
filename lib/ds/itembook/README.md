# lib/ds/itembook

Everything that is to be done, in one book: a tree of items, what waits for what, and how a thing was closed. A large
thing is an item with children. Pure, no clock. The state is a fold over facts, and a refused fact changes no byte.

The memory belongs to the caller: `itembook` points at one `itembook_state` (2,244,640 bytes) and `capacity` rows (488
bytes each, at most 32,768 count). With all rows the book has 18,235,424 bytes (computed). Both are plain data, all zero
is the empty book. The caller may read the rows.

| Fact | What it does | Refused when |
|---|---|---|
| `itembook_opened` | enters an item, at the top or below a parent | key without `seq`, unknown kind, origin or sight, title above 200 bytes, key used, parent unknown or closed, cause open already, a limit |
| `itembook_moved` | sets the stage table, the open stages stay | unknown, closed, or it has this table already |
| `itembook_stage_opened` | opens a stage, 0 to 63, beside those that are open | unknown, closed, stage above 63, or it is open already |
| `itembook_stage_closed` | closes one stage | unknown, closed, stage above 63, or it is not open |
| `itembook_reworded` | gives an open item new words: hash, length, title | unknown, closed, title above 200 bytes |
| `itembook_needs` | an item waits for another one for one reason, or no longer for this reason | one of the two is unknown or closed, reason not 1 to 16, the pair has this reason already (or does not have it), a ring, a limit |
| `itembook_closed` | says how, when and which other item | unknown, closed, unknown how, a child is open |
| `itembook_sweep` | takes out whole trees that were closed more than 7 days ago, gives the number of items | |
| `itembook_step_started` | marks a step as running on an open item | key without `seq`, unknown, closed, note, parked goal, empty root, stuck, step known, steps full |
| `itembook_step_ended` | ends a running step, adds use to item and root, counts faults | unknown, closed, unknown `costs`, step not open or for another item |
| `itembook_limited` | sets token, money and minute limits of an open item | unknown, closed, note |
| `itembook_goes_on` | gives new tries of both kinds after a fault limit | unknown, closed, nothing to ask |
| `itembook_goal_opened` | opens an item, and for a goal may park an open goal in the same fact | as `itembook_opened`, no such goal, goals full |
| `itembook_goal_parked` | parks an open goal | unknown, closed, no such goal |
| `itembook_goal_resumed` | resumes a parked goal, optionally parking another open goal | unknown, closed, no such goal, goals full |

What stays how long:

| What | Stays |
|---|---|
| an open item | until it is closed |
| the row of a closed item | until its whole tree has been closed for more than 7 days and a sweep comes |
| the cause of a closed item | 30 days after its latest close; earlier it goes only when 16,384 others were closed at the same time or later |
| "waits for" | until `itembook_needs` takes away its last reason or one of the two is closed; a double hands it on, see below |

| Limit | Number | Refusal |
|---|---|---|
| open items | 4,096 | `ITEMBOOK_OPEN_FULL` |
| rows, open and closed items | `capacity` | `ITEMBOOK_ROWS_FULL` |
| children of one item, open and closed | 32 | `ITEMBOOK_CHILDREN_FULL` |
| levels, the root is the first | 6 | `ITEMBOOK_TOO_DEEP` |
| items below one root, open and closed, without the root | 64 | `ITEMBOOK_TREE_FULL` |
| pairs "waits for" | 8,192 | `ITEMBOOK_PAIRS_FULL` |
| causes of closed items | 16,384 | none, the one with the earliest close goes, or does not come in |
| running steps | 4,096 | `ITEMBOOK_STEPS_FULL` |
| open goals | 4 | `ITEMBOOK_GOALS_FULL` |

- **Rows.** A closed item keeps its row until its tree leaves. So the caller needs rows for the open items and for all
  that is closed in a week.
- **A cause is three parts together:** the project of the item, `cause_kind` and the number `cause`. All three are
  compared; the book does not know what a kind means. The number 0 is no cause, whatever the other two say.
- **One cause, one open item.** The refusal `ITEMBOOK_CAUSE_IS_OPEN` names the item that is there. A closed item frees
  its cause.
- **`itembook_knows`** answers for a cause and a time: the open item, or the item that was closed last with this cause
  and how it ended, or key 0 when the cause is new. At exactly 30 days it is still known. The item itself may have left
  the book by then. `itembook_opened` has no time and does not look here: whoever opens an item asks first.
- **`itembook_closed_for`** says whether a cause was closed last with this version. The number and the kind of the
  version are compared, and version 0 is never the same as another one. While an item with this cause is open, and after
  the 30 days, the answer is no. The version is that of the close and not that of the item: who closes an item as "no
  fault" gives the version in which it was seen. How it ended is in `itembook_knows`.
- **Causes go by the time in the close,** not by the order of the facts. A close that comes late with an earlier time
  replaces no later one: not that of the same cause, and in a full table none at all. Of two closes at the same time the
  one that comes second counts as the later one.
- **Closed is closed.** An item closes after its children, and every later fact about it is refused. When the matter
  returns, a new item names the old one in `points_back`; the book keeps that key and does not look it up.
- **A key is used once** while its item is in the book. After the sweep the book no longer knows it.
- **Stages are a set.** `itembook_stages` gives 64 bits, bit 0 for stage 0. An item may begin with several in `stages`,
  or with none. A new try of a stage changes nothing here. A close does not ask for open stages, and a closed item keeps
  the set it had.
- **New words** change hash, length and title and nothing else. A title of length 0 leaves the old title.
- **Only kept, as they were said at the opening:** `part`, `asked_us`, `version`, `version_kind`, `level_by`.
- **A pair has a set of reasons.** `itembook_waits_for` gives it as bits, bit 0 for reason 1; 0 means that the first
  does not wait for the second. The item is free of the other one when the last reason is gone. Another reason for a
  pair that is there needs no room. The book itself uses only reason 3, for a double, and does not know what the others
  mean.
- **Rings.** A parent ends after its children, and a child starts only when its parent waits for nothing. So a parent
  cannot wait for something below it, nor a child for something above it, nor two families for each other in a circle.
  Brothers may wait for each other in one direction.
- **`itembook_waits`** is true when the item, or one above it, waits for an open item.
- **A close ends the waiting on both sides,** also when the item was dropped or replaced. Who must act on that looks
  before the close.
- **A double hands on who waits.** After a close with `ITEMBOOK_DOUBLE` all who waited for the closed item wait for the
  other one, in the same fact, for reason 3 (`ITEMBOOK_WHY_DOUBLE`) alone. Whoever waited for the other one already has
  one pair with it, and reason 3 joins the reasons that are there; all other waits stay as they are.
- **Where a double hands on nothing.** A wait that would make a ring ends: the wait of the other one itself, of what is
  above or below it, and of whatever it has to wait for, itself or through its parents. When the other one is closed as
  a double too, the item at the end of that line counts. When that one is closed or unknown, the waiting ends.
- **Seven days** count from the latest close in the tree. At exactly 7 days it still stays.
- **Private.** A child of a private item is entered as private, whatever the fact says. Sight 0 is private.

## Tries, limits and goals

- **A step is started and ended.** Its end counts once: a second end, or one for a step that never began, is refused. A
  key of a step is used once while the step is running; after it ends or its item closes, the book no longer knows it. A
  close forgets the steps that run; whoever wants their figures ends them first.
- **Tries.** A fault of the work costs one of 3, a fault from outside one of 5, all else none. The counts only grow.
  "Goes on" gives new tries of both kinds, counted from there. It also counts while the root is empty or a goal above
  is parked.
- **Limits.** Tokens and minutes hold. Money is only kept: it stops nothing, its hard limit is a purse elsewhere. All
  ones is "no limit" in a limit and "not known" in a figure; it is never added. A new item has no limit: the caller
  gives it one.
- **The root pays for all.** Each end is added to its item and to the root of the tree, not to the levels between. When
  the root is empty nothing below it starts, and only the root asks. What an item below has to ask comes when the root
  has room again.
- **`itembook_asks`** gives the one question that is due: faults of the work, faults from outside, tokens, minutes, in
  this order. The first two are answered by "goes on", the last two by a new limit.
- **`itembook_may_start`** says whether a step may start, with the reason, and `itembook_step_started` obeys it. It
  does not look at "waits for". A step that runs is never touched.
- **`itembook_left`** gives the smaller of what the item and its root have left. Minutes are rounded up, so 0 means at
  the limit.
- **Goals.** At most 4 are open (`goals` in `itembook`, 0 means 4). A fifth names the one that is parked for it, in the
  same fact. A parked goal holds all below it and asks nothing. The setting takes part in the fold: whoever folds old
  facts again must not use a smaller one than was in force then.
- **A note** is kept, never starts and takes no limit.

`tests/itembook_open_test.c` covers opening and the table, `tests/itembook_stage_test.c` the open stages,
`tests/itembook_words_test.c` new words and the same book twice, `tests/itembook_reason_test.c` the reasons of a pair,
`tests/itembook_version_test.c` the version of a close, `tests/itembook_limits_test.c` each limit,
`tests/itembook_wait_test.c` waiting and rings, `tests/itembook_close_test.c` closing, `tests/itembook_sweep_test.c` the
seven days, `tests/itembook_cause_test.c` causes and the 30 days, `tests/itembook_double_test.c` who waits after a
double, `tests/itembook_tries_test.c` tries and running steps, `tests/itembook_spend_test.c` limits and root spending,
`tests/itembook_goal_test.c` open goals, parking and notes, `tests/itembook_stop_test.c` stopping and continuing at
every fact. `tests/itembook_fuzz.c` applies random facts to 80 rows and compares rings, parents, counts, sweeps,
causes, versions, stages, lengths of words and who waits for which reasons with a plain search; the applied facts alone
must give the same bytes again. `tests/itembook_use_fuzz.c` applies random step, try, limit and goal facts to 16 rows
and checks every row figure, open goal count, running step count, `itembook_may_start`, `itembook_asks` and
`itembook_left` against a plain model; the applied facts alone must give the same bytes again.
