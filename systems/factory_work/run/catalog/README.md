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
| 14 | `run.container.wanted` | 24 bytes | none | an asker (the run screen) | `run.container` handles it |
| 15 | `run.container.stop` | 8 bytes | none | an asker (the run screen) | `run.container` handles it |
| 16 | `run.output.wanted` | 24 bytes | none | an asker (the run screen) | `run.output` handles it |
| 17 | `run.output.window` | 48 bytes | text: the lines, at most 49,344 bytes | `run.output` | the asker |
| 18 | `run.output.indexed` | 56 bytes | none | `run.output` | `run.output` folds it |
| 19 | `run.output.dropped` | 24 bytes | none | `run.output` | `run.output` folds it |
| 20 | `run.output.read` | 88 bytes | none | `run.output` | `run.output` handles it |
| 21 | `run.screen.pressed` | 16 bytes | none | `screen.run` (screen subsystem) | `run.screen` handles and folds it |
| 22 | `io.blob_stored` | 56 bytes | none | the blob driver, for the process driver's stores and `run.brief`'s | `run.brief` handles its own (#300) |
| 23 | `run.clone.wanted` | 64 bytes | none | the run screen | `run.clone` handles and folds it |
| 24 | `run.clone.based` | 48 bytes | none | `run.clone` | `run.clone` folds it |
| 25 | `run.clone.sized` | 16 bytes | none | `run.clone` | `run.clone` folds it |
| 26 | `run.clone.failed` | 24 bytes | none | `run.clone` | `run.clone` and `run.screen` fold it |
| 27 | `run.agent.read` | 128 bytes | 28 u64 records (224 bytes) | `run.agent` | `run.agent` folds it |
| 28 | `run.agent.step` | 24 bytes | none | `run.agent` | nobody (recorded only) |
| 29 | `run.agent.tool` | 64 bytes | none | `run.agent` | nobody (recorded only) |
| 30 | `run.agent.usage` | 64 bytes | none | `run.agent` | nobody (recorded only) |
| 31 | `run.agent.ended` | 128 bytes | none | `run.agent` | `run.agent` folds it; #304 will |
| 32 | `run.brief.wanted` | 24 bytes | none | an asker (#302 will) | `run.brief` handles and folds it |
| 33 | `run.brief.based` | 48 bytes | none | `run.brief` | `run.brief` folds it |
| 34 | `run.brief.compose` | 120 bytes | none | `run.brief` (internal) | `run.brief` handles it |
| 35 | `run.brief.ready` | 96 bytes | none | `run.brief` | `run.brief` (its slot is done) |
| 36 | `run.brief.failed` | 24 bytes | none | `run.brief` | `run.brief` folds it |
| 37 | `io.blob_part` | 24 bytes | the bytes, at most 65,480 | `run.brief` | the blob driver |
| 38 | `io.blob_close` | 32 bytes | none | `run.brief` | the blob driver |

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

All own entries but `run.output.indexed` are external, so another subsystem may fold them. `run.output.indexed`
is internal: only `run.output` folds it.

### `run.container.wanted` and `run.container.stop` (#292)

`run.container.wanted {run_id, task_id, wall_limit_ms}` asks for one container run; `run.container.stop {run_id}`
stops one. Both are handled by `run.container` (`systems/factory_work/run/run_container`), which turns them into
`run.wanted` and `proc.kill_wanted`. They were appended as entries 14 and 15.

### `run.output.*` (#293)

`run.output.wanted {run_id, first, count, stream, from_end}` asks for at most 48 lines of one stream of a run's
output, from line `first` or the last `count` lines; `run.output.window` answers with the cleaned lines in its text
tail, one per `\n`, and a `status` (0 whole, 1 cut, 2 unknown, 3 evicted, 4 missing). `run.output.indexed` records
one counted output chunk; `run.output.dropped` records a run's index (reason 1) or a stream's oldest chunk (reason
2) leaving the index. `run.output.read` is the internal second step of an answer: it repeats the request and names
the hashes of the two chunks the answer may read, because a handler may open a blob window only for a hash named
in its own record. All five are handled or folded by `run.output` (`systems/factory_work/run/run_output`). They
were appended as entries 16 to 20.

### `run.screen.pressed` and `io.blob_stored` (#294)

`run.screen.pressed {conn, button}` is a press on the run screen: button 1 is Start, 2 is Stop. The screen
subsystem's `screen.run` emits it from the stream's `ui.action`; it is external so that it may cross to this
subsystem. `io.blob_stored` is the `io` library entry: the blob driver pushes one for every output chunk the process
driver stores; modules read `proc.output_stored` instead. Both were appended as entries 21 and 22.

### The clone entries (#301)

`run.clone.wanted {run_id, task_id, wall_limit_ms, base}` asks for a run's own clone and then its container; `base`
is 40 lower-case hex, or all zero for the mirror's `HEAD`. `run.clone.based {run_id, base}` and
`run.clone.sized {run_id, bytes}` record the checked-out commit and the clone's disk use; the base is in the log
before `run.container.wanted` is. `run.clone.failed {run_id, task_id, step, reason}` ends a clone; reasons 1 bad,
2 taken, 3 full, 4 refused, 5 exit, 6 ended, 7 output, 8 mismatch, 9 stopped. They were appended as entries 23 to
26.

### The agent entries (#299)

`run.agent.read {run_id, index, records, layout, tally}` records one stdout chunk read by `run.agent`; its tail is
the scanner's state (`agent_scan`, layout 1), so the log alone rebuilds the reader. `run.agent.step`,
`run.agent.tool {.., state, name}` and `run.agent.usage {.., tokens, cost_micro}` are OpenCode's step, tool and
usage lines; `chunk` and `offset` point at the line in the stored chunk. `run.agent.ended {run_id, task_id,
exit_code, outcome, cause, signal, tally}` is the harness's outcome: 1 success, 2 failed, 3 timeout, 4 quota,
5 crashed; causes 0 none, 1 wall, 2 stopped, 3 killed, 4 lost, 5 refused, 6 auth, 7 quota, 8 provider, 9 error,
10 signal, 11 exit, 12 empty, 13 silent. They were appended as entries 27 to 31.

### The brief entries (#300)

`run.brief.wanted {run_id, task_id, wall_limit_ms, issue}` asks for a run's brief from JUI issue `issue`, then its
clone. `run.brief.based {run_id, base}` records the mirror's `HEAD`, the commit the brief quotes and the clone checks
out. `run.brief.compose {run_id, issue, card, rules, base}` is internal: the hashes of `gh`'s JSON and of
`AGENTS.md`. `run.brief.ready {run_id, task_id, bytes, issue, hash, base}` says `brief.md` is in place;
`run.brief.failed {run_id, task_id, step, reason}` ends a brief: reasons 1 bad, 2 taken, 3 full, 4 refused, 5 exit,
6 ended, 7 output, 8 issue, 9 no done, 10 rules, 11 store. `io.blob_part` and `io.blob_close` are the `io` library
entries `run.brief` stores the brief with. They were appended as entries 32 to 38; the types are in
`run_brief_events.h`.

On merge, the catalog name `factory.run` (scope 3) and the order of these thirty-nine entries become permanent.

`run.lock` is generated with:

```
python3 -I -B tools/evlock.py write systems/factory_work/run/catalog > systems/factory_work/run/catalog/run.lock
```
