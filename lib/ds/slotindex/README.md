# lib/ds/slotindex

Finds the slot of a row in a table of up to 65,536 rows by a hash of its key, so a lookup or an eviction does not walk
the table. The table stays with its owner: the index holds slot numbers only and never sees a key. It is plain data, so
it can be part of a folded state; all zero is the empty index.

| Part | Content |
|---|---|
| `slotindex` | 524,288 bytes: the first slot of each of 65,536 buckets, and for each slot the next one of its bucket; a link is the slot plus 1, 0 is none |
| `slotindex_of_number`, `slotindex_of_bytes` | the bucket of a 32-bit key (multiplicative) and of a byte key (FNV-1a, then the same) |
| `slotindex_first`, `slotindex_next` | the slots of a bucket, newest first, `SLOTINDEX_NONE` at the end; the caller compares the keys |
| `slotindex_add` | puts a slot into a bucket; a slot is in one bucket at most, so drop it first when its row is replaced |
| `slotindex_drop` | takes a slot out of a bucket; nothing when it is not in it |

A slot above 65,535 is ignored and a link above 65,536 reads as none, so a damaged index never reads outside itself. A
damaged index can hold a loop: `slotindex_drop` stops after 65,536 steps, and a caller that walks a bucket bounds its
steps the same way.

| Test | Covers |
|---|---|
| `tests/slotindex_test.c` | the empty index, one bucket with many slots, drops at the front, middle and end, a ring of 65,536 rows replaced twice over, the spread of keys, links and slots out of range, a loop |
| `tests/slotindex_kit.c` | for the tables that use the index: fills an index from preset rows, and checks that an index lists every used row once, in its own bucket, and nothing else |
| `tests/slotindex_fuzz.c` | adds and drops against a plain array of buckets |
