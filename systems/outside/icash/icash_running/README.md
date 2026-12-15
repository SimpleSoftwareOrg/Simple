# outside.icash running helper

`icash_running` holds the calendar rules by which `icash.sync` decides whether the venue runs: a published or
completed event of a brand runs from `ICASH_RUNNING_LEAD_S` (3,600) before its start to `ICASH_RUNNING_TAIL_S` (3,600)
after its end. Up to `ICASH_RUNNING_SCAN` (16) events of `outside_venue`'s calendar are looked at, the same way for
both questions:

- `icash_running_open`: does an event run now?
- `icash_running_next_open`: the earliest time, within a horizon, at which an event that does not run yet starts to
  run (its start less the lead), or `INT64_MAX`.

It holds no fold and no module rule: a helper of the `icash` subsystem (ruling BU1), used by `icash.sync`'s pick
(`icash_sync_running`, which also counts a receipt of the last 30 minutes) and its need (the wait of the receipts pass
for the next event, a data time). It came out of `icash_sync` with `icash_wait` to give that package room under the
2,000-line limit, as `icash_absent` did.

| File | Content |
|---|---|
| `icash_running.h` | constants, the two rules |
| `src/icash_running.c` | which events count, the lead and the tail, both rules |
| `tests/icash_running_test.c` | 2 tests: the lead and tail of a running event and the statuses that run, the next opening |

`icash_sync_select_test` and `icash_sync_wake_test` drive the same rules through the module.
