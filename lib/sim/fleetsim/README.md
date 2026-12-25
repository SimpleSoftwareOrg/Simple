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

Not here: a failed sync, a lost disk, a machine that never comes back, clocks that drift.

`tests/fleetsim_link_test.c` and `tests/fleetsim_host_test.c` have a script for each kind, `tests/fleetsim_step_test.c` a stop at every
file step, `tests/fleetsim_script_test.c` and `tests/fleetsim_meet_test.c` the rules above.

## Random runs

`tests/fleetsweep_plan.c` makes a whole run from one seed: 3 to 5 nodes, 12 to 40 jobs, 5 to 21 fault rows. Every fault ends and every
machine comes back. A quarter of the jobs comes only after the last fault. `tests/fleetsweep_ledger.c` notes each start and end of a
program from `BEGAN`, `ENDED` and `FAULTED`; it never asks head or node. It reads the head's log and the end files from the simulated disks.
The ledger does not hold who writes a list: here one head is the only writer, and a simulation with several copies of a list
needs a ledger of its own.

| Check | Holds in each run |
|---|---|
| 0 | the run could be made with at most 200 asks, and no process stopped that the script did not stop |
| 1 | no key starts twice, and none has both a start and a stored `not_started` |
| 2 | exclusive work never lives twice at the same time |
| 3 | every end is in its end file or, with the same figures, as `ended` in the head's log |
| 4 | each stored job has one result, equal to the ledger's, or `job_dropped` with 8 tries that have no result in the ledger |
| 5 | from 120 s after the last fault, no job waits longer than 90 s while it has a place or fits on a reachable machine |
| 6 | the demand of the open tries never exceeds a machine |
| 7 | a second run of the seed gives the same trace, and the head's log folds to the state the head had |

A job waits when no box of it is starting or running. Check 3 looks for the end file right after each end, and excuses only an end whose
machine crashed before the file was on the disk: nobody can know it. An end that the node wrote itself, because it found none, does
not count. A delay counts as a fault until its last frame can have arrived.

`fleetsweep FIRST_SEED SEEDS [PLANTED_FAULT]` runs any range and ends with 1 when a run was red. A red run prints its seed and its fault
rows, in the form of the table in `tests/fleetsweep_fixed_test.c`: a find is kept there, because a seed means another run as
soon as the generator changes. **Repeat 1,000 seeds in release when the head, the node or the simulation changes:**

    gate/tools/buck2 run --target-platforms toolchains//:linux_release //lib/sim/fleetsim:fleetsweep -- 1 1000

Seeds 1 to 100 are tests (`tests/fleetsweep_seed_test.c`). The planted faults, all in `tests/fleetsweep_plant.c`, show that the checks can be
red; `tests/fleetsweep_plant_test.c` keeps a seed for each, and `tests/fleetsweep_fixed_test.c` written scripts:

| Number | Planted | Check |
|---|---|---|
| 1 | a box starts 2 s before its start record is on the disk | 1 |
| 2 | the list of closed keys is deleted when a node starts again | 1 |
| 3 | a `forget` is forged when a program ends | 3 |
| 4 | the head's log loses its last group whenever the head stops | 3, 4, 7; with exclusive work 2 |
| 5 | a rule that never places jobs above 20 GB | 5 |
| 6 | a placement that sees twice the memory | 6 |
| 7 | one random draw more in the second run | 7 |
| 8 | a box port that says "gone" while the box is starting | 1 |
| 9 | the end file of every fourth box is not written, on a machine that lives | 3 |
