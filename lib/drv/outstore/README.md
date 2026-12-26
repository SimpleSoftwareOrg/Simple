# lib/drv/outstore

Outputs of build steps, each one file under its SHA-256: in a folder in memory, and what does not fit in one on disk. Several programs
use both at once. It holds no state of its own: the folders and the rows of `outindex` are all there is.

| Call | What it does |
|---|---|
| `outstore_put`, `outstore_put_file` | stores bytes, or a file that a step wrote, and gives the digest |
| `outstore_use` | says that a workspace uses a known output |
| `outstore_note` | writes the rows of all puts and uses since, then the caller's results. Before it other programs know nothing of them |
| `outstore_open` | a descriptor that can only be read. The content is checked when this program reads it for the first time |
| `outstore_pin`, `outstore_unpin` | what is pinned stays. Pin first, then open |
| `outstore_settle` | keeps the two limits: what moves, what goes. Call it when the answer is out |

| Answer | Means |
|---|---|
| `MISSING` | not there, or damaged: make it again. Another call may still find the damaged file, see below |
| `NOT_GIVEN` | the step did not write the file it named, or it is no plain file |
| `BUSY` | another program held the lock for a second: call again |
| `FULL` | no more rows: call `outstore_settle`, then again. From `outstore_settle` itself: too much is pinned |
| `NO_ROOM` | the machine, never a red step. From `outstore_settle`: the index disk had no room during a turn, listing a folder under the lock, or a note; `report->turns` counts the turns that ran and the report keeps what already moved or went. Free disk space and call `outstore_settle` again |
| `DAMAGED`, `FAILED` | the machine, never a red step |

The text of a step's result is stored as an output too; the row of the step names its digest. Before a found result is used, all outputs
it names must open. Each output has a row whose key is its own digest.

A file without a row belongs to nobody and counts as used when this program started. A row without a file goes.

Files are written and removed only under the lock of `outindex`, so each has one writer. An `outstore_open` of a sound file and
an unpinned put of what is there already need no lock, except that the put or use after 630 waiting rows notes those first. Every pin
takes the lock, also that of a pinned put, so it can answer `BUSY` when the output is there. Decisions are made and carried out under
the lock, at most 1,024 orders or 256 MiB at a time. The lists before that are read without it. When a page of a list cannot be read,
mostly because another program removed a file meanwhile, it is read once more under the lock: then `BUSY` when the lock is not free, and
`FAILED` only when it cannot be read there either.

`outstore_open` removes a damaged file only under the lock. When the lock is busy, the answer is `MISSING` too, but the file stays until
an open or a settle reads it and has the lock. A put looks only at the size: until then it takes a damaged file of the right size for
the output and writes nothing, and the next open says `MISSING` once more.

`outstore_settle` keeps 1,024 rows of `outindex` free: when they are missing, the outputs unused for longest go, also below the limits.

When a turn of `outstore_settle` ends with `FULL` or `NO_ROOM`, no further turn runs. `outstore_settle` still calls `outstore_note` once and
returns the worse of the turn's answer and the note's answer in this order: `OK`, `BUSY`, `FULL`, `NO_ROOM`, `DAMAGED`, `FAILED`. When a turn
ends with `BUSY`, `DAMAGED` or `FAILED`, `outstore_settle` stops without the last note and returns that answer. Today a turn itself can
return `NO_ROOM` (from `outindex_hold`); `FULL` comes from `outstore_note` and follows the same rule if a turn returns it.

The memory is the caller's: 53.9 MB (51.4 MiB), and a room as large as the largest output.

## Times

Measured on a local filesystem (full `fsync` enabled, `-O2`):

| Operation | Measured |
|---|---|
| `put` of 100 kB (with `fsync`) | 7.9 ms |
| `open` first time (100 kB, checks SHA-256) | 0.81 ms |
| `open` second time (checked) | 3.8 us |
| `settle` with 1,000 files (no moves) | 4.4 ms (1 turn) |
| `settle` with 10,000 empty files (no moves) | 64.9 ms (1 turn) |
| `settle` with 100,000 empty files (no moves) | 3.81 s (1 turn) |
| `settle` moving 1,024 files of 100 kB, five readings | 8.2, 11.4, 15.5, 15.6 and 22.7 s (1 turn, the lock held all the time) |
| `settle` moving 2,025 files (1,025 of 100 kB, 1,000 of a few bytes), one run | 52.5 s in 2 turns; the longer one held the lock for 29.6 s |

The machine was busy with other work, so the times vary much. The folder "in memory" lay on the same real disk as the disk folder: each
move waited for `fsync` of the new file and of both folders. With a folder that is really in memory nothing was measured.

In the mixed run a turn took small and large files in the order of their digests; its first 1,024 held 521 of 100 kB.

Other programs wait one second for the lock. During such a turn their calls that need it (a put of something new or with a pin, a pin, an
unpin, a note, a settle) answer `BUSY`. Between two turns the lock is free. `OUTSTORE_TURN_ORDERS` is 1,024.
