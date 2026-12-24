# tools/hwmeter

Honest numbers of a machine: what it has, split into ours, others and free. The line it writes is `lib/fmt/hwline`.

| Header | Job |
|---|---|
| `hwparts.h` | the arithmetic: growth of counters, and levels to `size`, `ours`, `others`, `free` |
| `hwfold.h` | the lines of one minute become the three lines `mean`, `min` and `max` |
| `hwlevel.h` | which control groups are levels |
| `hwread.h` | one snapshot of processor, memory, swap and pressure, read through a table of functions |
| `hwsys.h` | the real table |

## The parts

A level is something with a limit: the hardware, then each control group (cgroup) above us. `hwparts_split` takes the levels, each with its
limit and the room left in it, and our own use:

- `size` is the smallest limit, `free` the smallest room left, `others` is `size - ours - free`. So `others` is also what a neighbour takes
  from a shared parent group.
- The three parts always add up to `size` and none is negative. The numbers are not read at the same instant, so two cases need a rule, and
  both set `bent`: when `ours + free` is over `size`, `free` gives way; when `ours` alone is over `size`, it is cut to `size`.
- Our use unknown: `size` and `free` stay, `others` is unknown. A limit or a room unknown: everything is unknown and the result is false.
- `hwparts_grown` is false when a 64-bit counter went back: it was started anew. `hwparts_grown32` is for counters that really pass their end.

## The minute

`hwfold_add` adds a line to an accumulator of the caller; no lines are kept. `hwfold_line` gives one of the three lines.

- The mean is weighted by `span_ms`, over the seconds in which the value was known, and rounded down. When all four parts were known in the
  same seconds, `others` is worked out from the other three, so that the parts add up. They add up in `mean` only.
- An unknown value does not count; a column that was always unknown stays unknown. `seen` is the number of lines that went in.
- `lost` and `bent` are sums, the same in all three lines: a mean of 3 lost lines in 60 would be 0 and hide the hole.
- A line of another machine, a line that is itself a summary, a span of 0 and more than 4,294,967,295 ms in all are refused.

## The snapshot

`hwread_levels` runs once: it finds our own group and the levels. `hwread_shot` fills a snapshot in the caller's storage. Memory is in KiB,
time in microseconds, processor limits in thousandths of a thread.

- **Levels.** Level 0 is the hardware. Then each group from the highest visible one down to the deepest common parent of our own group and all
  given groups, that one included. The program's private group below it is no level. At most 16 levels and 4 given groups; a given group inside
  another one is refused. When our own group cannot be found below `/sys/fs/cgroup`, that is an error at the start.
- **Processor.** The threads of `/proc/stat`, only those in `cpuset.cpus.effective` of the lowest level that has this file. Busy is user, nice,
  system, irq, softirq and steal; a tick is 10 ms. Waiting for a disk is idle.
- **Memory.** The use of a group is `memory.current` without `active_file`, `inactive_file` and `slab_reclaimable`; these three are the cache.
  Files in tmpfs cannot be dropped, so they stay in the use. The hardware uses `MemTotal - MemAvailable`.
- **The whole.** Cache, tmpfs and pressure of the whole stand in level `whole`: the highest visible group when it has `memory.current`, because
  `/proc` shows the host inside a container; else the hardware.

| Seen | Value |
|---|---|
| limit file absent and `cgroup.controllers` of that group can be read, or the word `max` | `INT64_MAX`, so that the smallest limit is right |
| any other error, a cut text, a text that fills the 64 KiB buffer, a folder that is gone, an absent use file | `HWLINE_UNKNOWN` |

A limit above a container cannot be seen from inside. `hwread` has 66 KB and a snapshot 2.8 KB: keep them as static data.
