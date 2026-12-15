# outside.icash backfill helper

`icash_backfill` holds the state and the pure rules of the F515 backfill of past nights that `icash.sync` runs: the
window of a request (`from_utc`, the start of the first night, to `until_utc`, the start of the night after the last;
`eutime` with offset 7,200 and the EU summer rule; at most 92 nights), the listing offset, the ring of 4,096 receipt ids
with its counters (`listed`, `fetched`, `dropped`, `asked`), the pace (6 s after each call, fresh for one tick), the
streak (60 doubling to 900), `Retry-After` (600 without one, at most 3,600) and the three attempts of an unreadable
answer. It holds no fold and no module rule: a helper of the `icash` subsystem (ruling BU1), used by `icash.sync`,
which keeps the struct as its `backfill` member and decides from the records which rule applies.

It came out of `icash_sync` in F515, when the backfill would have taken that package over the 2,000-line limit (as
`icash_text` in P749). It reads no catalog: night ranges, outcomes and answers are `icash.sync`'s.

| File | Content |
|---|---|
| `icash_backfill.h` | constants, `icash_backfill` (16,432 bytes), the rules |
| `src/icash_backfill_queue.c` | the window, the ring, the page check and the next page, the work test |
| `src/icash_backfill_pace.c` | pace, tick, waits, streak, pages and lines done, attempts, a refusal |
| `tests/icash_backfill_test.c` | 8 tests: the window, the ring and its wrap, doubling and waits, the pace, pages and lines, attempts, a refusal and the next page |

`icash_sync`'s tests (`icash_sync_backfill_test`, `icash_sync_backfill_pick_test`, the fuzz) drive the same rules
through the module's records.
