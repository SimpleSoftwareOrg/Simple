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

## Files

`nodework.lock` is made by `python3 -I -B tools/evlock.py write lib/mod/nodework/catalog`. `tests/nodework_lock_test.c` checks it
against the catalog, `tests/nodework_rows_test.c` every row, size and code, `tests/nodework_payload_test.c` the smallest and the
largest record of each entry, each range at its edge, each reserved field and the number of tries.
