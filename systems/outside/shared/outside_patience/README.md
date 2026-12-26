# outside_patience

How long a read from an outside service may take. One exchange holds the whole process (see `lib/drv/https`), so a
service that hangs must not hold it for the full limit each time. A read that is not answered in time is asked again
by its sync module, so a short limit costs only time; but a list that really needs longer must still arrive.

- The limit of a read is `OUTSIDE_PATIENCE_SHORT_MS` (5 s).
- Every third try of the same operation that comes after two late ones has the module's own long limit. When that one
  is late too, the count begins again: short, short, long.
- Any other end of the operation, good or bad, sets its count back to 0. Another operation's end changes nothing, so
  a slow list is not kept short by the quick ones between its tries.
- A module that begins a list again at its first page after a late one must not call `outside_patience_after` for a
  page that was answered and is not the last: the quick first page would set the count back, and the slow page behind
  it would never get its long try. A late page is always counted. In `d1_sync` this is one rule: the count changes
  when the list has ended, by its last page or by a failure.
- Writes do not ask here: they keep their own limit, because a write that is cut off may have been done. The log-in of
  `icash_request` keeps its own limit too.

The count is one 32-bit number in the module's state, two bits for each of 16 operations. The module folds its own
`ended` event with `outside_patience_after` and asks `outside_patience_ms` when it starts a call. A new start of the
process begins at 0.

| Function | Result |
|---|---|
| `outside_patience_ms(late, operation, long_ms)` | the limit of the next try; `long_ms` for an operation from 16 on or a `long_ms` of 5 s or less |
| `outside_patience_after(late, operation, is_late)` | the count after a try; `is_late`: it ended as `TIMEOUT` |

`tests/outside_patience_test.c`: the row short, short, long; the other ends; the independence of all pairs of
operations; the edges.
