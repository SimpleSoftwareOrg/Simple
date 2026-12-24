# lib/sim/boxsim

Scripted programs ("boxes") on one simulated machine, up to 40 at once. They need time to start, use processors,
memory, disk, disk operations and network, and slow each other down. No real process and no file: the caller's two
hooks write the files. The storage is the caller's; the module moves no clock and uses whole numbers only.

A script has up to 4 steps. A step has work of three kinds, the most it takes of each at once, and memory and disk in
use:

| Kind | Work | Most at once |
|---|---|---|
| `BOXSIM_CPU` | milliseconds of one reference core | thousandths of a core of this machine |
| `BOXSIM_DISK_OPS` | operations | operations a second |
| `BOXSIM_NETWORK` | bytes | bytes a second |

- **Sharing**, for each kind alone: when the wishes exceed the machine, every box gets the same fraction of its wish.
  Finished work wishes nothing. A step ends when all its work is done, at the next whole millisecond.
- **Ends:** `EXIT` after the last step (never, when `endless`); `MEMORY` or `DISK` when a step begins that needs more
  than the box's own limit; `WALL` at `wall_ms` after the program began (0: no limit), unless the last work is done at
  that moment; `STOPPED` by `boxsim_stop`. Code and digest are 0 unless the cause is `EXIT`. `cpu_ms` and
  `memory_bytes` are what the box used, the memory at its highest.
- **Hooks:** `started` runs at the end of the start, before the program; when it says false, the program does not run
  and `ended` is not called. `ended` runs after each end of a program. A hook may call `boxsim_crash`.
- `boxsim_stop` of a box that is starting, and `boxsim_crash` (the machine died), end boxes without `ended`.
- `boxsim_advance` brings the boxes to a time, change by change; `now_ms` is the time of the change while a hook runs.
  `boxsim_next_ms` is the next change (`BOXSIM_NEVER`: none). Start and stop happen at the time of the last advance.
  While a machine is stalled its boxes do nothing: the caller then keeps back their time.
- The limits of memory and disk are the box's own. Whether all boxes fit on the machine is not looked at.
