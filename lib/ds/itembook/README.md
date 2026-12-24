# lib/ds/itembook

Everything that is to be done, in one book: a tree of items, what waits for what, and how a thing was closed. A large
thing is an item with children. Pure, no clock. The state is a fold over facts, and a refused fact changes no byte.

The memory belongs to the caller: `itembook` points at one `itembook_state` (1,998,872 bytes) and `capacity` rows (400
bytes each, at most 32,768 count). Both are plain data, all zero is the empty book. The caller may read the rows.

| Fact | What it does | Refused when |
|---|---|---|
| `itembook_opened` | enters an item, at the top or below a parent | key without `seq`, unknown kind, origin or sight, title above 200 bytes, key used, parent unknown or closed, cause open already, a limit |
| `itembook_moved` | sets stage table and stage | unknown, closed, or it stands there already |
| `itembook_needs` | an item waits for another one, or no longer | one of the two is unknown or closed, the pair is there already (or is not there), a ring, a limit |
| `itembook_closed` | says how, when and which other item | unknown, closed, unknown how, a child is open |
| `itembook_sweep` | takes out whole trees that were closed more than 7 days ago, gives the number of items | |

What stays how long:

| What | Stays |
|---|---|
| an open item | until it is closed |
| the row of a closed item | until its whole tree has been closed for more than 7 days and a sweep comes |
| the cause of a closed item | 30 days after its latest close; earlier it goes only when 16,384 others were closed at the same time or later |
| "waits for" | until `itembook_needs` ends it or one of the two is closed; a double hands it on, see below |

| Limit | Number | Refusal |
|---|---|---|
| open items | 4,096 | `ITEMBOOK_OPEN_FULL` |
| rows, open and closed items | `capacity` | `ITEMBOOK_ROWS_FULL` |
| children of one item, open and closed | 32 | `ITEMBOOK_CHILDREN_FULL` |
| levels, the root is the first | 6 | `ITEMBOOK_TOO_DEEP` |
| items below one root, open and closed, without the root | 64 | `ITEMBOOK_TREE_FULL` |
| pairs "waits for" | 8,192 | `ITEMBOOK_PAIRS_FULL` |
| causes of closed items | 16,384 | none, the one with the earliest close goes, or does not come in |

- **Rows.** A closed item keeps its row until its tree leaves. So the caller needs rows for the open items and for all
  that is closed in a week.
- **A cause is three parts together:** the project of the item, `cause_kind` and the number `cause`. All three are
  compared; the book does not know what a kind means. The number 0 is no cause, whatever the other two say.
- **One cause, one open item.** The refusal `ITEMBOOK_CAUSE_IS_OPEN` names the item that is there. A closed item frees
  its cause.
- **`itembook_knows`** answers for a cause and a time: the open item, or the item that was closed last with this cause
  and how it ended, or key 0 when the cause is new. At exactly 30 days it is still known. The item itself may have left
  the book by then. `itembook_opened` has no time and does not look here: whoever opens an item asks first.
- **Causes go by the time in the close,** not by the order of the facts. A close that comes late with an earlier time
  replaces no later one: not that of the same cause, and in a full table none at all. Of two closes at the same time the
  one that comes second counts as the later one.
- **Closed is closed.** An item closes after its children, and every later fact about it is refused. When the matter
  returns, a new item names the old one in `points_back`; the book keeps that key and does not look it up.
- **A key is used once** while its item is in the book. After the sweep the book no longer knows it.
- **Rings.** A parent ends after its children, and a child starts only when its parent waits for nothing. So a parent
  cannot wait for something below it, nor a child for something above it, nor two families for each other in a circle.
  Brothers may wait for each other in one direction.
- **`itembook_waits`** is true when the item, or one above it, waits for an open item.
- **A close ends the waiting on both sides,** also when the item was dropped or replaced. Who must act on that looks
  before the close.
- **A double hands on who waits.** After a close with `ITEMBOOK_DOUBLE` all who waited for the closed item wait for the
  other one, in the same fact. `itembook_waits_for` then says `ITEMBOOK_WAITS_BY_DOUBLE`. Whoever waited for the other
  one already waits once and keeps the reason; all other waits stay as they are.
- **Where a double hands on nothing.** A wait that would make a ring ends: the wait of the other one itself, of what is
  above or below it, and of whatever it has to wait for, itself or through its parents. When the other one is closed as
  a double too, the item at the end of that line counts. When that one is closed or unknown, the waiting ends.
- **Seven days** count from the latest close in the tree. At exactly 7 days it still stays.
- **Private.** A child of a private item is entered as private, whatever the fact says. Sight 0 is private.

Tries, limits of tokens and time, and which item comes next: not here.

`tests/itembook_open_test.c` covers opening and moving, `tests/itembook_limits_test.c` each limit,
`tests/itembook_wait_test.c` waiting and rings, `tests/itembook_close_test.c` closing, `tests/itembook_sweep_test.c` the
seven days, `tests/itembook_cause_test.c` causes and the 30 days, `tests/itembook_double_test.c` who waits after a
double. `tests/itembook_fuzz.c` applies random facts to 80 rows and compares rings, parents, counts, sweeps, causes and
who waits with a plain search; the applied facts alone must give the same bytes again.
