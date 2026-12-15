# outside.icash wait helper

`icash_wait` holds the wait arithmetic of `icash.sync`'s need and back-off:

- **A wait:** `icash_wait`, a number of seconds and whether it is a data time (a time read from data, which the clock
  may move: `clockwake`).
  - `icash_wait_plain` makes a plain wait and `icash_wait_data` the wait until a data time (0 once it is due, at most
    `CLOCKWAKE_DATA_MAX_S`).
  - `icash_wait_larger` and `icash_wait_smaller` pick between two waits; of two equal waits, the result is a data time
    only when both are.
- **The back-off:** `icash_wait_doubled` doubles a base for each failure after the first, up to a cap. The streak, from
  `icash_wait_streak`, stops at `ICASH_WAIT_STREAK_MAX` (8).

It holds no fold and no module rule: a helper of the `icash` subsystem (ruling BU1), used by `icash.sync`
(`_need.c`, `_fail.c`). It came out of `icash_sync` with `icash_running` to give that package room under the
2,000-line limit, as `icash_absent` did.

| File | Content |
|---|---|
| `icash_wait.h` | the wait, the streak limit, the rules |
| `src/icash_wait.c` | plain, data, larger, smaller, doubled, streak |
| `tests/icash_wait_test.c` | 3 tests: larger and smaller with data times, a data wait, the doubling and the streak |
