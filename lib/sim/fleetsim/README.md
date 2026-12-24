# lib/sim/fleetsim

One head and up to 23 nodes in one deterministic run. It joins `netsim`, one `machinesim` per host, `boxsim` and `nodekeep`
on each node, and on the head the real host core `evhost` with its event file on the simulated disk.

Host 0 is the head, node numbers are host numbers. The caller brings the application, its tables and memory, the disk of
the head and a script for each box. The states of event modules are static, so a process holds one fleet at a time. A
fleet is large and must not move after `fleetsim_init`.

`fleetsim_run_to` jumps to the next moment at which anything is due and moves all clocks there. Then always in this order:
frames, boxes, nodes, head. The head takes all waiting frames before its turn, and has a turn at least every 1,000 ms and
a beat every 2,000 ms. `false` means that the network had no room for a frame, so the run says nothing.

- Boxes live on when the process of their node is killed. A stalled machine gives its boxes no time.
- A frame for a process that is down, or for a machine that does not run, is lost.
- `fleetsim_kill` stops a process, `fleetsim_start` starts it again from its disk.
- A process stops by itself, in the same round, when a write of its own fails or when its machine has no disk any more, also
  when it was a box that wrote. It counts in `stops`, and so does a start that fails. After `simfs_revive` a call of
  `fleetsim_start` starts it again. Whoever crashes a machine on purpose kills its process first; then nothing counts.
- `fleetsim_ask` stores a job and returns its number, 0 when the head did not take it.
- `trace` is a running sum over every note. `watch` sees the same notes; it may send a frame or arm a fault of a disk,
  but calls no function of this module.
