# lib/sim/fleetsim

One head and up to 23 nodes in one deterministic run. It joins `netsim`, one `machinesim` per host, `boxsim` and `nodekeep`
on each node, and on the head the real host core `evhost` with its event file on the simulated disk.

Host 0 is the head, node numbers are host numbers. The caller brings the application, its tables and memory, the disk of
the head and a script for each box. The states of event modules are static, so a process holds one fleet at a time. A
fleet is large and must not move after `fleetsim_init`.

`fleetsim_run_to` jumps to the next moment at which anything is due and moves all clocks there. Then always in this order:
faults, frames, boxes, nodes, head. The head takes all waiting frames before its turn, and has a turn at least every 1,000 ms
and a beat every 2,000 ms. `false` means that the network had no room for a frame, so the run says nothing.

- Boxes live on when the process of their node is killed. A stalled machine gives its boxes no time.
- A frame for a process that is down, or for a machine that does not run, is lost.
- `fleetsim_kill` stops a process, `fleetsim_start` starts it again from its disk.
- A process stops by itself, in the same round, when a write of its own fails or when its machine has no disk any more, also
  when it was a box that wrote. It counts in `stops`, and so does a start that fails. After `simfs_revive` a call of
  `fleetsim_start` starts it again. Whoever crashes a machine on purpose kills its process first; then nothing counts.
- A failed write of a box on a disk that lives on does not stop the process. Without its `started` file the box is gone before
  its program begins.
- `fleetsim_ask` stores a job and returns its number. **0 means unknown, not "not stored":** when the head dies right after the
  write, the job is in its log and runs later.
- `trace` is a running sum over every note. `watch` sees the same notes; it may send a frame or arm a fault of a disk,
  but calls no function of this module.
- Speed with 3 nodes on one core of a busy machine: about 700 simulated minutes a second in release, 170 with sanitizers.

## The script of faults

`setup.faults` has up to 32 rows: `at_ms`, `lasts_ms`, `kind`, `host`, `other`, `amount`. `fleetsim_init` copies them, and is
false for a row outside this table. A row ends at `at_ms + lasts_ms`.

| Kind (`FLEETSIM_...`) | Effect while it lasts | `amount` |
|---|---|---|
| `LINK_CUT`, `LINK_STALL` | the way from `host` to `other` is cut, or its frames wait. One of the two is the head | 0 |
| `LINK_LOSS`, `LINK_DOUBLING` | frames of that way are lost, or arrive twice | parts per million |
| `LINK_DELAY` | up to `amount` ms more for each frame, which may overtake others | 1 to 600,000 |
| `PROCESS_KILL` | the program of `host` is down (0: the head). Its boxes live on, the boot number stays | 0: at once; k: at its k-th file step |
| `MACHINE_CRASH` | the machine is down, its boxes are gone, it comes back with another boot number | the same; a write of a box is a step too |
| `MACHINE_STALL` | nothing on the machine runs, for 1 to 30 s; its frames are lost | 0 |
| `WALL_JUMP` | the wall clock jumps once; `lasts_ms` is 0 | ms, forwards or backwards |

- Rows may overlap. A link has the worst of its rows; a host comes back when no row holds it down any more, and after a stall.
  A crash ends the stalls that began before it. A machine that comes back during a later stall, or one of the same millisecond,
  stands still to its end.
- Rows that begin or end in the same millisecond take hold together. Their order in the script changes only the order of the notes.
- Frames sent after the end of a `LINK_DELAY` are on time again. Those sent while it lasts keep their delay, so the last of them may
  arrive up to `amount` ms after the end. Each takes one of the 512 places of the network until then.
- With a file step k the count begins at `at_ms` and goes over all turns, starts and `fleetsim_ask` of the program. A row whose
  step does not come before its end does nothing. The disk's fault is armed only while the program has its turn, and the disk
  is revived at once, because the machine did not stop. **It also drops what the program had not synced: harsher than a real
  killed process, whose writes the system keeps.**
- While such a row waits for its step, faults that a caller arms on the same disk are lost.
- A stop by the script does not count in `stops`. The note `FAULTED` says host and kind when a row takes hold.
- Each way and each machine has its own random stream: a removed row does not shift what the others draw.

Not here: random scripts, a failed sync, a lost disk, a machine that never comes back, clocks that drift.

`tests/fleetsim_link_test.c` and `tests/fleetsim_host_test.c` have a script for each kind, `tests/fleetsim_step_test.c` a stop at every
file step, `tests/fleetsim_script_test.c` and `tests/fleetsim_meet_test.c` the rules above.
