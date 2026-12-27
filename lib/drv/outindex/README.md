# lib/drv/outindex: what a machine remembers between two builds

The programs that build are started anew for each question, and several run at once. What one of them learned lies here for the next
one: which step had which result, and which warm folder (slot) holds which tree. Two programs never get the same slot. It holds digests
only; the outputs themselves, what is dropped and which slot is best are the matter of others.

All memory is the caller's: the struct `outindex` has 30.5 MB, so `static`. One thread uses it.

## The calls

| Call | What it does |
|---|---|
| `outindex_open(index, ports)`, `outindex_close(index)` | Reads the file, or begins one. Close gives back all locks |
| `outindex_hold(index)`, `outindex_release(index)` | Takes the lock of the file and reads what others wrote since. Hold it for decisions about the store, for milliseconds |
| `outindex_find`, `outindex_count`, `outindex_at` | Look into memory, as it was at the last `hold` or write. No lock |
| `outindex_add(index, results, count)` | Results: key, digest, owner (workspace and edit; workspace 0 is nobody) and hour of the last use. The same key again replaces the row, also within one call; the hour never goes back |
| `outindex_use(index, keys, count, hour)` | A later hour of use. Writes nothing when the hour is not later or the key is not known |
| `outindex_drop(index, keys, count)` | The keys are gone |
| `outindex_slots(index, slots)` | The rows of all 16 slots, and whether each is in use now. Project 0: nothing is there |
| `outindex_slot_take(index, number, slot)` | Takes the lock of the slot, then gives its row. `TAKEN` at once when somebody uses it. One slot for each index |
| `outindex_slot_write(index, slot)`, `outindex_slot_leave(index)` | A new row for the slot that is held; gives the slot back |
| `outindex_pin(index, digests, count)`, `outindex_unpin(...)` | Says what this program reads. Pinned twice needs two unpins. At most 16,384, else `FULL` and nothing is pinned. A call that failed changed nothing |
| `outindex_pins(index, place, pinned)` | Only while the file is held: the pins in one of 64 places. The list is good until the next call |

A write takes the lock itself when the caller does not hold it. Give many rows in one call: up to 630 rows are one write with one sync.

| Answer | Means |
|---|---|
| `BUSY` | The lock of the file was not free within 1 s |
| `FULL` | 262,144 keys are known. The rows before that one were added. Or: no room for more pins, or 64 programs have pins already |
| `NO_ROOM`, `FAILED` | The disk is full, or did not do it. Of many rows the first ones can be there. The file is read again at once, and the memory has what the file has; when that fails too, it holds less or nothing until the next call that takes the lock |
| `DAMAGED` | The pins of a living program cannot be read: drop nothing now |

## The rules

- **A row is read after the lock is taken**, never before. So a slot always comes with the row that its last user wrote.
- **Told `TAKEN`, do not ask again at once.** Each question takes the lock of the file for a moment, and the one that has the slot needs that
  lock to write its row; it looks for it every 10 ms. Eight programs that asked without a pause slowed each other down many times over.
  Wait until somebody has left a slot, or take another one.
- **Pin first, then open.** Who drops outputs holds the file and asks all 64 places first. A pin that comes later waits, and its
  program then finds that the output is missing.
- **Every row has a sum.** Reading ends at the first row that is not right. What followed is not known. That costs work and gives no
  wrong result. A last row that is not complete is cut off: nobody has read it. For any other wrong row the file is written anew without
  the rest and has a new number, so that a running program that had read more reads all again.
- That writing needs room for a second file. Without it the old file is emptied first. When the program dies just then, or
  there is still no room, all is learned again.
- Nobody else writes or shortens the file while a program uses it: a file that others made shorter is not always noticed.
- A slot's row can be older than its folder: when the program died before it wrote the row, or when the row was cut off. Compare it with
  the note in the folder.
- When more than half of the rows are out of date, the file is written anew and renamed. When that fails, the old file stays in use, and
  the next write tries again.
- The kernel frees the locks of a dead program. Pins whose lock is free are removed by the next one who looks there.

## Files in the folder

| Name | Holds |
|---|---|
| `index` | Rows of 104 bytes in the byte order of the machine: first the head with a number that changes when the file is written anew, then 16 slots, then all others |
| `pins-00` to `pins-63` | The digests that one program reads |
| `index.lock`, `slot-00.lock` ..., `pins-00.lock` ... | Locks. Empty, and never deleted while a program may use the folder |

The locks and files are ports; `lib/io/posix_flock`, `lib/io/posix_fs` and `lib/io/posix_clock` fit. The four locks are four objects, and
`folder` is the path of the same folder that `files` has open, at most 1,000 bytes. The folder lies on a disk of this machine.

## Times

Ten new programs, each opens the file for the first time. Shared workstation, load 10, file in the page cache:

| Rows | Middle | Nine of ten | Slowest |
|---:|---:|---:|---:|
| 100,000 | 9.7 ms | 13 ms | 139 ms |
| 262,144 | 25 ms | 37 ms | 42 ms |

The goal was 50 ms for 100,000 rows; one opening of ten missed it on the busy machine. `hold` and `release` with nothing new take 8 microseconds. The time of a sync was not measured: it
depends on the disk, and the lock is held for it.

## Tests

| Test | What it shows |
|---|---|
| `outindex_process_test` | Real processes, files and locks: a result found by another one, 1,000 visits of two slots by 8 processes, and during each visit a ninth one is refused, pins of a killed and of a living one, a lock that stays taken |
| `outindex_damage_test` | The file cut at every length and changed at every byte; a running program after each row was damaged and another one cut the file; a stop at every file step; writing anew, also without room |
| `outindex_result_test`, `outindex_slot_test`, `outindex_pin_test` | Each call and each refusal, over the simulated disk |
| `outindex_full_test` | 262,144 keys and one more; 100,000 rows |
| `outindex_fuzz` | Three programs with any calls, faults, deaths, cuts and damaged rows against a model; any bytes and any rows with a right sum as files |

A loss of power on a real machine is not tested.
