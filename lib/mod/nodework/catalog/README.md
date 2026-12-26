# nodework library catalog

The `nodework` library catalog (`EV_SCOPE_LIBRARY`): what a head and its nodes say to each other about tries of jobs, and what
the head keeps in its log about it. It defines no kind numbers. Every entry is external and consumed.

| Index | Entry | Bytes | Way | Content |
|---|---|---|---|---|
| 0 | `nodework.report` | 64 + 96 a try, at most 32 | node to head | the whole list of the node's tries |
| 1 | `nodework.want` | 96 | head to node | an order: `run`, `stop` or `forget` |
| 2 | `nodework.refused` | 24 | node to head | why a try was not started |
| 3 | `nodework.beat` | 48 | both, never stored | sign of life, with the last time and starts heard from the other side |
| 4 | `nodework.job_wanted` | 96 | into the head | a job; its number is that of this stored record |
| 5 | `nodework.node_changed` | 8 | into the head | `healthy`, `suspect` or `away` |
| 6 | `nodework.look` | 8 | head's log | now is a moment to place; it says nothing else |
| 7 | `nodework.placed` | 24 | head's log | a new try of a job on a node |
| 8 | `nodework.ended` | 72 | head's log | the end of a try, and whether it is the job's result |
| 9 | `nodework.not_started` | 32 | head's log | a try closed without a start |
| 10 | `nodework.job_dropped` | 16 | head's log | a job given up: book full, or too many tries |

## Meaning of the fields

- **Key** of a try: `cluster`, `epoch`, `seq`; `seq` is the number of the stored `placed` record. So `placed` itself carries only
  `cluster` and `epoch`. The epoch is always 1 for now. No part of a key is 0.
- **Demand**, also the size of a machine: memory, disk space and network a second in bytes, `cpu_milli` in thousandths of a core,
  disk operations a second. The ranges end at 1/1,024 of the number's type, so 1,024 demands can be added without overflow.
- `node` is a host number, 0 to 23. In a `beat` and a `refused` it is that of the sender, in a `want` that of the
  node the order is for. `number` rises with every report of one start of the node.
- `cause` has the numbers of `lib/fmt/attemptfile`. It is 0 for a try that has not ended.
- A digest of zeros is "not known". `cpu_ms` and `peak_kib` have 32 bits, so that a try fits 96 bytes: a larger figure is
  written as all ones.
- `job_wanted`: `kind` 0, `run_ms` and `processor_ms` all ones are "not known"; `forecast` is the version of the prognosis, 0 for statistics.
- `wall_limit_ms` ends at 7 days. In a `want` it may be 0, because only `run` uses job, demand, wall limit and spec digest.

Ranges are checked by `lib/rt/evcat`. It cannot check one field against another: a `run` without a wall limit, or an ended try
without a cause, is for the reader to refuse.

## The head's book (`nodebook_book.h`, target `:book`)

What the head knows about its tries, and what a node's report means for it, as plain functions without I/O. They lie here
because a module may use only the catalog of another module, and placement reads the same state as `nodework/nodebook`.

`nodebook_state` holds 256 jobs, 256 tries and 24 nodes. `nodebook_compare(row, entry)` gives one action for one row and one
entry of a newer report; no row, or no entry, is `NULL`.

| Head \ node | absent | accepted | running | ended |
|---|---|---|---|---|
| ordered | `RUN` | `RUN` | `START` | `STORE` |
| started | `LOSE` | `LOSE` | `NOTHING` | `STORE` |
| stopping, never seen started | `STOP` | `STOP` | `START_AND_STOP` | `STORE` |
| stopping, seen started | `LOSE` | `LOSE` | `STOP` | `STORE` |
| closed, or no row | `RELEASE` | `STOP` | `STOP` | `FORGET` |

- `STORE`: store the end, close, order `forget`. `LOSE`: close as `lost`. `REFUSE`: close as `not_started`. `RELEASE`: free the row.
- Another spec digest closes an open row: `REFUSE` when it was never seen started, else `LOSE`. A digest not known, on either
  side, counts as equal. A key of another epoch gives `NOTHING`. An end without a cause counts as `lost`.

The folds `nodebook_book_on_*` change the state by one stored record:

- `job_wanted` takes a free row; with a full book nothing changes. The row keeps the expected processor time.
- `placed` makes an `ordered` try, if `nodebook_takes_placed`: epoch 1, an unfinished job, fewer than 32 tries on the node, and
  for this job no open try on the same node and at most one on another.
- `want` marks an open try as stopping when it is a `stop` for the node of that try.
- `report`, when newer by `starts` and `number`: keeps the node's figures, ends `no_room`, marks tries as started and frees the
  closed ones the node dropped. A node counts its starts from 1.
- `ended` closes a try. An end by `exit`, `wall`, `memory` or `disk` is a result.
- `not_started` closes a try never seen started and frees its row at once. Only with the reason `other_work` the row stays until
  the next report, because the node holds something under that key. `no_room` stops new work for the node until its next report.
- `node_changed` sets the health; `rt.started` sets every node to `suspect`.
- A job is finished by its result, or by its 8th try without one. The fold of the closing record does this, not that of
  `job_dropped`: in a step `look` comes before `job_dropped`, and must not see the job waiting. So `job_dropped` and `refused`
  have no fold.
- An open try uses room (`nodebook_room_used`). Every try that has a row uses one of the node's 32 places.
- The row of a finished job is free as soon as no try row is left.

## Files

`nodework.lock` is made by `python3 -I -B tools/evlock.py write lib/mod/nodework/catalog`. `tests/nodework_lock_test.c` checks it
against the catalog, `tests/nodework_rows_test.c` every row, size and code, `tests/nodework_payload_test.c` the smallest and the
largest record of each entry, each range at its edge, each reserved field and the number of tries. `tests/nodebook_compare_test.c`
checks every pair of the table of the book, with equal, other and unknown digests, `tests/nodebook_fold_test.c` the folds.
