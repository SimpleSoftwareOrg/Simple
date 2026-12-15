# outside.icash next helper

`icash_sync_next` holds the state of `icash.sync` (`icash_sync_sync`, 21,408 bytes) and the pure rules that read it:
which call comes next, when the next one is needed, and the counts, the queue and the fetched ring they use. It holds no
fold, no handler and no module: a helper of the `icash` subsystem (rulings BU1 and BU1b), used by `icash.sync`, whose
folds write the state and whose tick emits the call chosen here. The rules themselves are in `../icash_sync/README.md`.

It came out of `icash_sync` when that package reached the 2,000-line limit (as `icash_absent` and `icash_backfill`). Its
functions keep the prefix `icash_sync_`. From the `icash` catalog it uses types and constants only.

| File | Content |
|---|---|
| `icash_sync_next.h` | constants, `icash_sync_sync` with its layout asserts, the rules |
| `src/icash_sync_plan.h` | what the files of this package share |
| `src/icash_sync_pick.c`, `_push.c` | the choice of the next call; the writes to iCash |
| `src/icash_sync_doubt.c` | whether an unanswered add is held, may be sent again or must be told |
| `src/icash_sync_due.c` | whether the live sync still has a listing or a receipt to work on, and whether the backfill is due |
| `src/icash_sync_need.c` | when the next call is needed |
| `src/icash_sync_count.c`, `_queue.c` | counts and times; the queue and the fetched ring |
| `tests/icash_sync_next_test.c` | the limits of each narrow field: streaks, fresh bits, outcomes, ring places, page flags |

`icash_sync`'s tests (the fuzz included) drive every rule here through the module's records.
