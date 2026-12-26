# lib/ds/outbook

Which build outputs stay in memory, which go to disk, and which go away. The book knows where each output lies and who needs it.
It gives one order at a time, so that two limits in bytes hold and nobody deletes by hand. **The book touches no file**, has no
clock and no lock.

| Call | What it does |
|---|---|
| `outbook_init` | an empty book over rows and three queues of the caller, each `row_count` long. For 262,144 rows: 23.1 MB and 3.1 MB |
| `outbook_put` | a new output, or a use of a known one. Known with another size: refused. Above 2^40 bytes: refused |
| `outbook_use` | a later time of use; the time never goes back |
| `outbook_pin`, `outbook_unpin` | counted. No order names a pinned output |
| `outbook_done` | an agent is done: what its workspace owns and is not in `keep` is marked and goes first. Returns how many are newly marked |
| `outbook_next` | the next order, `MOVE` to disk or `DROP`. It looks and changes nothing |
| `outbook_carried` | the order was carried out: now the book changes. False when the output is unknown, lies elsewhere or is pinned now |
| `outbook_lose` | the file is gone or damaged: the row goes, pinned or not |

## Who owns an output

Workspace 0 is nobody, and also a version. An output that somebody else than its owner uses belongs to nobody, for good, and stays
under the two limits only. A use takes the mark of `outbook_done` back.

## What goes, the first line that fits

"Oldest" is the longest unused; at the same time the smaller digest. Pinned ones never count here, but their bytes do.

1. The oldest marked one, else the oldest **owned** one that nobody used for 24 hours: `DROP`. This holds for kept ones too.
2. The disk holds more than its limit: `DROP` the oldest on disk.
3. The memory holds more than its limit. Its oldest is larger than the whole limit of the disk: `DROP` it. It fits beside what the
   disk holds: `MOVE` it. Else `DROP` the older one of it and the oldest on disk.
4. No row is free: `DROP` the oldest of all.

## How to work with it

- Take an order, do it, say `outbook_carried`, all under the lock of the store. Between the two change nothing else in the book.
- When an order failed, say nothing and end the round: the same order comes again.
- After `OUTBOOK_FULL` carry out orders until one of them was a `DROP`, then put again. A `MOVE` frees no row, and it comes first when
  the memory is above its limit too. When all outputs are pinned there is no order and no room.
- An output that is used on disk stays on disk. The caller pins here what other processes read, before he asks.
- An order costs some tens of comparisons, `outbook_done` one walk over all rows.

## Tests

- `outbook_limits_test.c`: the two limits, pins, the full table.
- `outbook_owner_test.c`: owners, `outbook_done`, the day without use.
- `outbook_order_test.c`: orders that failed or came twice; 4,096 outputs in order.
- `outbook_model_test.c`: 20,000 random steps in each of three books against a plain model without queues; the sums are added up anew
  after every step. `outbook_fuzz.c` does the same with free limits and steps, and at the end both limits hold.
