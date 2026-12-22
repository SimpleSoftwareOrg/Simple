# factory.run catalog

The subsystem catalog of the `run` subsystem of the `factory` system (system 1, scope 3, kinds from 12,288), #290.
Its own three entries come first; the rest are listed from the `proc` library catalog (#287) and the `clock`
library catalog. The module `run.keep` (`systems/factory_work/run/run_keep`) handles and folds them.

| Index | Entry | Fixed part | Tail | Emitted by | Used by |
|---|---|---|---|---|---|
| 0 | `run.wanted` | 64 bytes | text: `program`, `cwd`, `cred_ref`, `args`, at most 65,424 bytes | an asker | `run.keep` handles it |
| 1 | `run.refused` | 24 bytes | none | `run.keep` | the asker |
| 2 | `run.lost` | 40 bytes | none | `run.keep` | the asker; layout of `docs/factory-events.md` |
| 3 | `proc.start_wanted` | 80 bytes | the `run.wanted` tail, unchanged | `run.keep` | the process driver |
| 4 | `proc.started` | 24 bytes | none | the driver | `run.keep` folds it |
| 5 | `proc.output_stored` | 56 bytes | none | the driver | `run.keep` folds it |
| 6 | `proc.exited` | 72 bytes | none | the driver | `run.keep` folds it |
| 7 | `proc.kill_wanted` | 24 bytes | none | `run.keep` | the process driver |
| 8 | `proc.killed` | 40 bytes | none | the driver | `run.keep` folds it |
| 9 | `proc.timed_out` | 48 bytes | none | the driver | `run.keep` folds it |
| 10 | `proc.unknown` | 24 bytes | none | the driver | `run.keep` folds it |
| 11 | `proc.start_refused` | 24 bytes | none | the driver | `run.keep` folds it |
| 12 | `clock.tick` | 16 bytes | none | the clock driver | `run.keep` |
| 13 | `clock.wake` | 8 bytes | none | `run.keep` | the clock driver |

### `run.wanted`

`run.wanted` is `proc.start_wanted` without `starts`, `corr_id` and `deadline_us`, plus `task_id`. Its fields and
ranges are those of `proc.start_wanted`:

| Field | Range |
|---|---|
| `wall_limit_ms` | 1 to 86,400,000 |
| `cpu_limit_ms` | 0 to 86,400,000 |
| `arg_count` | 0 to 256 |
| `program_bytes` | 1 to 64 |
| `cwd_bytes` | 0 to 256 |
| `cred_ref_bytes` | 0 to 128 |
| `args_bytes` | 0 to 64,976 |
| `stream_mask` | 0 to 3 |

### `run.refused` and `run.lost`

`run.refused` reasons: 1 `at_capacity` (four runs are live), 2 `duplicate` (the `run_id` is still in the table).

`run.lost` reasons: 1 `restarted` (a start with no `proc.started` at `rt.started`), 2 `deadline` (no answer by the
deadline after the kill request).

All three own entries are external, so another subsystem may fold them.

On merge, the catalog name `factory.run` (scope 3) and the order of these fourteen entries become permanent.

`run.lock` is generated with:

```
python3 -I -B tools/evlock.py write systems/factory_work/run/catalog > systems/factory_work/run/catalog/run.lock
```
