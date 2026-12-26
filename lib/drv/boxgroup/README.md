# boxgroup: a group of its own for each try, with its own limits

`lib/drv/boxgroup` uses the kernel's control groups, version 2 (a group of processes with limits and an account of its use), on Linux 5.14 or
later. A job that takes more than it was promised is stopped itself, and not its neighbour. All memory is the caller's `boxgroup` (about 3 KiB).
It never waits. The five calls to the kernel go through the table `boxgroup_sys`; the real one is `boxgroup_sys_libc`.

## The life of a try

| Step | Does |
|---|---|
| `boxgroup_init` | checks the call and names the group after the key, such as `c1-e1-a7` (`group.folder`); touches nothing |
| `boxgroup_open` | steps into the group `keepers`, makes the group and writes its limits |
| `boxgroup_enter` | the caller steps into the group |
| the caller starts the program | it and all its children belong to the group from their first moment |
| `boxgroup_leave` | the caller steps back into `keepers` |
| `boxgroup_cause` | `ATTEMPTFILE_CAUSE_MEMORY` when the kernel ended something in this group for memory, else `ATTEMPTFILE_CAUSE_NONE`, also for a try without a group; asked before closing |
| `boxgroup_close` | ends everything in the group and removes it, with the groups inside it |

| Answer | Meaning |
|---|---|
| `BOXGROUP_OK` | done |
| `BOXGROUP_BUSY` | from `open` or `close`: something in the group has not ended yet, or more groups inside are left to remove; call again a little later |
| `BOXGROUP_NOT_LIMITED` | from `open` with `must`: no group, or a named limit could not be set. Nothing may start |
| `BOXGROUP_FAILED` | the kernel refused; the same call may be tried again |
| `BOXGROUP_WRONG_CALL` | not open, or open already |

Only after `open` and `enter` both said `BOXGROUP_OK` may the program start.

- A group of the same key that is already there is a leftover. `open` closes it and makes a new one; it is never used again.
- `close` also works without `open`: this is how the group of a dead keeper is removed.
- `close` steps back into `keepers` before it ends anything. When that fails it ends nothing, so a caller never ends itself.

## The parent folder

The caller names a folder that was handed over to it: it can read `cgroup.controllers` there, make the group `keepers` and step into it. When one of
these fails, or no parent is named, there is no group: the program starts where the caller is, and every named limit is `not limited`.

- **No process may stay in the parent folder itself**, or the kernel gives its controllers to no group in it. The program that starts the
  keepers needs a group of its own too, such as `keepers`.
- When systemd hands the folder over, the unit needs `Delegate=`. Without it systemd ends the whole unit after the first program that was
  ended for memory (`OOMPolicy=stop`).

## Limits

A limit of 0 is not named: it is not set and not reported. `group.not_limited` has one bit for each named limit that could not be set, because its
controller is missing or the kernel refused the value.

| Bit | Files | Meaning |
|---|---|---|
| `BOXGROUP_MEMORY` | `memory.max`, `memory.swap.max` = 0, `memory.oom.group` = 1 | no swap; over the limit the whole group ends together. The bit is set when one of the three fails |
| `BOXGROUP_WEIGHT` | `cpu.weight` | 1 to 10,000; decides only when the machine is full |
| `BOXGROUP_OPERATIONS` | `io.max`, `riops` and `wiops` | operations a second of the disk `disk_major:disk_minor`. The kernel counts reads and writes apart: each may reach the limit |
| `BOXGROUP_WRITTEN` | `io.max`, `wbps` | written bytes a second of the same disk |
| `BOXGROUP_PROCESSES` | `pids.max` | processes and threads at once |

## What to know

- The whole calling process steps into the group. Between `enter` and `leave` none of its threads may start another program, and the caller itself
  would end with the group if the memory ran out in this moment. So it calls `leave` right after the start.
- The cause is also `memory` when the kernel ended something in the group because the whole machine had no memory left.
- One `close` takes at most 1,024 steps, down into a group or up after removing one, and then says `BOXGROUP_BUSY`. The deepest path that fits needs at
  most 511 steps down, so once all programs have ended, each call removes groups until none is left. On a real kernel one call that
  removed 453 groups, one inside the other, took 0.2 s.
- A group inside whose path is longer than 1,023 bytes cannot be removed: the answer is `BOXGROUP_FAILED` each time.
- The limits hold back a program that takes too much by mistake. A program of the same user can write to the files of its own group.
- Not here: making the parent folder, a limit for the network or for disk space, reading what was used.

## Tests

| Test | Covers |
|---|---|
| `boxgroup_open_test` | the limits are there before the start, the steps, wrong calls |
| `boxgroup_limit_test` | each controller and each file missing, no parent, `must` |
| `boxgroup_close_test` | leftovers, a busy group, deep and many groups inside, a caller that is still inside |
| `boxgroup_cause_test` | the forms of `memory.events` |
| `boxgroup_sys_test` | the real table over plain folders |
| `boxgroup_program_test` | real programs in real groups |
| `boxgroup_fuzz` | any answer of the kernel: no path outside the parent, no start without a limit under `must`, no end of the caller |

`boxgroup_program_test` needs `BOXGROUP_PARENT`, the path of a folder that was handed over; without it the test says `SKIPPED` and the reason. The
program must be started from a group next to the folder or below it, because the kernel asks for the right to write to the group above both.
