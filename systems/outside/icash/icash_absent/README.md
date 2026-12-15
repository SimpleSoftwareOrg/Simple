# outside.icash absent helper

`icash_absent` holds the table and the pure rules of the receipts that iCash answers as absent (#86): 16 rows of
receipt, answer count, put count, first and last time (24 bytes each) and `next`, the round-robin place used when every row is
counted (392 bytes). A receipt is gone after three absent answers whose first and last are at least two hours apart
(`ICASH_ABSENT_ANSWERS`, `ICASH_ABSENT_SPAN_S`). It holds no fold and no module rule: a helper of the `icash`
subsystem (ruling BU1), used by `icash.sync`, which keeps the struct as its `absent` member at the same offset (4,536)
and decides from the records which rule applies.

It came out of `icash_sync` when that package reached the 2,000-line limit (as `icash_text` in P749 and
`icash_backfill`). It reads no catalog: which receipts are queued, listed or answered is `icash.sync`'s.

| File | Content |
|---|---|
| `icash_absent.h` | constants, `icash_absent_row`, `icash_absent`, the rules |
| `src/icash_absent.c` | find, track (a free row, then an uncounted row, then round robin), drop, clear (the puts stay), give up, note an answer (a due one counts as a put, up to `ICASH_ABSENT_PUTS`) |
| `src/icash_absent_due.c` | the count of a receipt, whether its next absent answer makes it gone, whether its puts are spent or it is given up |
| `tests/icash_absent_test.c` | 6 tests: puts and giving up, tracking and a full table, notes and their times, drop and clear, when a receipt is due |

`icash_sync_gone_test` and the `icash_sync` fuzz drive the same rules through the module's records.
