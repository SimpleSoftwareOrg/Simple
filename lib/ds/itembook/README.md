# lib/ds/itembook

Everything that is to be done, in one book: a tree of items, what waits for what, and how a thing was closed. A large
thing is an item with children. Pure, no clock. The state is a fold over facts, and a refused fact changes no byte.

The memory belongs to the caller: `itembook` points at one `itembook_state` (557,068 bytes) and `capacity` rows (392
bytes each, at most 32,768 count). Both are plain data, all zero is the empty book. The caller may read the rows.

| Fact | What it does | Refused when |
|---|---|---|
| `itembook_opened` | enters an item, at the top or below a parent | key without `seq`, unknown kind, origin or sight, title above 200 bytes, key used, parent unknown or closed, cause open already, a limit |
| `itembook_moved` | sets stage table and stage | unknown, closed, or it stands there already |
| `itembook_needs` | an item waits for another one, or no longer | one of the two is unknown or closed, the pair is there already (or is not there), a ring, a limit |
| `itembook_closed` | says how, when and which other item | unknown, closed, unknown how, a child is open |
| `itembook_sweep` | takes out whole trees that were closed more than 7 days ago, gives the number of items | |

| Limit | Number | Refusal |
|---|---|---|
| open items | 4,096 | `ITEMBOOK_OPEN_FULL` |
| rows, open and closed items | `capacity` | `ITEMBOOK_ROWS_FULL` |
| children of one item, open and closed | 32 | `ITEMBOOK_CHILDREN_FULL` |
| levels, the root is the first | 6 | `ITEMBOOK_TOO_DEEP` |
| items below one root, open and closed, without the root | 64 | `ITEMBOOK_TREE_FULL` |
| pairs "waits for" | 8,192 | `ITEMBOOK_PAIRS_FULL` |

- **Rows.** A closed item keeps its row until its tree leaves. So the caller needs rows for the open items and for all
  that is closed in a week.
- **One cause, one open item.** The refusal `ITEMBOOK_CAUSE_IS_OPEN` names the item that is there. A closed item frees
  its cause key. 0 is no cause.
- **Closed is closed.** An item closes after its children, and every later fact about it is refused. When the matter
  returns, a new item names the old one in `points_back`; the book keeps that key and does not look it up.
- **A key is used once** while its item is in the book. After the sweep the book no longer knows it.
- **Rings.** A parent ends after its children, and a child starts only when its parent waits for nothing. So a parent
  cannot wait for something below it, nor a child for something above it, nor two families for each other in a circle.
  Brothers may wait for each other in one direction.
- **`itembook_waits`** is true when the item, or one above it, waits for an open item.
- **A close ends the waiting on both sides,** however the item was closed, also when it was dropped or a double. Who
  must act on that looks before the close.
- **Seven days** count from the latest close in the tree. At exactly 7 days it still stays.
- **Private.** A child of a private item is entered as private, whatever the fact says. Sight 0 is private.

Tries, limits of tokens and time, and which item comes next: not here.

`tests/itembook_open_test.c` covers opening and moving, `tests/itembook_limits_test.c` each limit,
`tests/itembook_wait_test.c` waiting and rings, `tests/itembook_close_test.c` closing, `tests/itembook_sweep_test.c` the
seven days. `tests/itembook_fuzz.c` applies random facts to 80 rows and compares rings, parents, counts and sweeps with
a plain search; the applied facts alone must give the same bytes again.
