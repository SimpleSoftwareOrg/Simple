# tools/hwmeter

Honest numbers of a machine: what it has, split into ours, others and free. The line it writes is `lib/fmt/hwline`.

    hwmeter print MACHINE SECONDS GROUPS [FOLDER [FOLDER]]
    hwmeter keep MACHINE OUT GROUPS [FOLDER [FOLDER]] [seconds=DAYS] [minutes=DAYS]
    hwmeter send MACHINE-NUMBER SOCKET GROUPS [FOLDER [FOLDER]]
    hwmeter others SECONDS GROUPS

`print` writes the header and then one line a second to stdout; `keep` writes files into the folder `OUT`, see below. `MACHINE` is a label for the lines, `SECONDS` 0 means without end, `GROUPS` is one to
four cgroup paths with commas between them, such as `/work/box,/work/other`; in a container it is `/`. A `FOLDER` is watched: the space of its file system and the disk below it. Root is not needed; cgroup v2 is. Exit
code 0: done, or stopped by SIGTERM or SIGINT; 1: a clock or the output failed; 2: refused, with one line on stderr.

| Header | Job |
|---|---|
| `hwparts.h` | the arithmetic: growth of counters, and levels to `size`, `ours`, `others`, `free` |
| `hwfold.h` | the lines of one minute become the three lines `mean`, `min` and `max` |
| `hwlevel.h` | which control groups are levels |
| `hwread.h` | one snapshot of processor, memory, swap and pressure, read through a table of functions |
| `hwturn.h` | two snapshots become one line |
| `hwdisk.h` | disks and watched folders: the snapshot, and two of them into the line |
| `hwnet.h` | network cards: the same |
| `hwheat.h` | temperatures, once a minute |
| `hwevent.h` | turns one line into a `measure.machine` record and back |
| `hwloop.h` | waits for the next multiple of the pace and writes the line |
| `hwprint.h` | the command `print` |
| `hwsend.h` | the command `send` |
| `hwothers.h` | the command `others`: the top foreign control groups once a minute |
| `hwname.h` | the names of the files, and the time in them |
| `hwkeep.h` | lines to files, new files and removal of old ones |
| `hwstore.h` | the command `keep` |
| `hwsys.h` | the real files, clocks and output |
| `hwburn.h` | does a known amount of work and measures it itself |
| `hwjudge.h` | the line about that work, and its comparison with the report |

## Reading the numbers

- **Ours** is only what runs below the given paths. Containers that shall count must be started with one common parent group; all others are in
  `others`.
- **An empty field is unknown, never 0.** A counter that went back, or was unknown in one of the two snapshots, gives empty fields for that
  line: a group that was deleted or made again. Memory and swap are the values at the end of the interval. A group made again whose counters
  already passed the old ones within one second is not noticed. When the set of threads changes, the processor is unknown for one line.
- `cpu_ours_held` counts the quota of the given group itself, not of groups inside it. It is empty when that group has no quota: then no
  periods pass. With several groups all must have known counters; the highest counts.
- **Pressure** (`cpu_wait` and the others) is also high when a quota holds threads. The processor is short only when `cpu_free` is low too.
  With several groups `*_wait_ours` is the highest.
- `cpu_ours_limit` and `mem_ours_limit` are the sum over the given groups, empty when one of them has no limit.
- A late loop does not catch up: `span_ms` is the time that really passed, the rates use it, and `SECONDS` counts passed seconds, not lines.
- `self_cpu_us` is the program's own processor time per second.

- `bent` counts the dimensions of a line whose parts had to be cut to fit. That is normal on a busy machine while `others` is near 0: the
  numbers are read a few milliseconds apart. A group that is a level and a given group too, such as `/` in a container, is read once.

## Disks

- **All real disks together** (`read_ops` to `write_kib`): those where `/sys/dev/block/M:m/device/uevent` can be read. Partitions, loop, dm, md and
  zram devices are left out, so nothing counts twice. At most 64 disks; with more these fields are empty.
- `*_ours` is the sum of `io.stat` over the given groups, for the same disks. When one group has no `io.stat` it is empty and not a part of it.
- **There is no `free`** for operations and bytes: no honest size is known without a benchmark. The totals are those of the devices, also inside a
  container; so are `disk0_` and `disk1_`.
- **A watched folder**: `size_kib` and `free_kib` of its file system (`free` is what a program without root may use), then `busy`, `write_wait_us` (the
  mean per write, empty without a write), `read_kib` and `write_kib` of the device below. A partition stands for its whole disk; a dm or md
  device has numbers of its own. A file system without a device in `/proc/diskstats`, such as an overlay, has its space and empty disk fields.
- A device is the same as before only with the same number and name. A new, vanished or exchanged one, or one whose counters went back, gives empty
  fields for one line.

## Network and temperature

- **All real cards together** (`net_in_kib`, `net_out_kib`): those where `/sys/class/net/NAME/device/uevent` can be read, so bridges and virtual
  cards do not count twice. Without any real card, as in a container, everything but `lo` counts; with nothing left the fields are empty. At
  most 256 cards. The totals are those of the network namespace of the program. A card that comes, goes or starts anew: empty for one line.
- `net_size_kib` is the sum of the known link speeds, one direction. A card without a link has none. It is empty when no speed is known.
- **Temperatures** are read every 60 seconds and repeated in between. `cpu_heat` is the highest `temp1_input` of the sensors `k10temp`, `coretemp`,
  `zenpower` and `cpu_thermal` among `hwmon0` to `hwmon31`. `disk0_heat` and `disk1_heat` belong to the disks below the watched folders; no
  other disk is asked, because the question is a command to the disk. Sensors are looked for at the start and again when reading fails.
- **What can stay empty without root**: temperatures, when the machine has no such sensor (most virtual machines), when the kernel module is not
  loaded (`drivetemp` for SATA disks), for dm and md devices, and below 0 degrees; `net_size_kib` on wireless and some virtual cards;
  `*_ours` of disks, when the `io` controller is not handed to the group.

## The files

`keep` runs until it is stopped. `OUT` must exist; nothing is written outside it.

| | Seconds | Minutes |
|---|---|---|
| Name | `hw1s-<yyyymmdd>T<hhmmssmmm>.csv` | `hw1m-<yyyymmdd>T<hhmmssmmm>.csv` |
| Contents | one line a second | `mean`, `min` and `max` of each minute |
| New file | at the start and at each UTC hour | at the start and at each UTC day |
| Kept | 14 days after its hour | 731 days after its day |

`seconds=DAYS` and `minutes=DAYS` at the end of the call say other days, 1 to 3,650.

- The time in the name is `at_ms` of the first line. A line belongs to the minute, hour and day in which it ends.
- Lines go out once a minute, seconds and minute together, when the first line of the next minute is there. A crash loses the lines of the
  running minute; a clean stop writes them, also when SIGTERM or SIGINT comes more than once: only SIGKILL ends `keep` at once. While the
  disk is slow no line is taken, so the next one has a long `span_ms`.
- A file of an earlier start is never opened for writing again, and neither is a file after a failed write: the next minute begins a new
  one. When its name is taken already, that minute is lost instead. A file that stayed empty after a failed write is removed at once, so a
  full disk leaves no empty files behind.
- Each new file removes at most 2 old ones of its kind. Only names of exactly this form count, and the age is read from the name.
- Below 2 GiB of free space no lines of seconds are written, lines of minutes go on.
- `lost` counts the lines of both kinds that were not written since the line before it in the same file. So each kind of file tells of all
  holes on its own; do not add them up. Lines lost in a crash are in no `lost`; the times show that hole.

DuckDB reads a folder with a fixed list of columns. Without the list a column that is empty everywhere would come back as text; `whole` and
`ignore_errors` drop a line that a crash has cut.

```sql
select * from read_csv('hw1s-*.csv', header = true, delim = ',', auto_detect = false, ignore_errors = true,
    columns = {
        'at_ms': 'BIGINT', 'span_ms': 'BIGINT', 'fold': 'VARCHAR', 'seen': 'BIGINT', 'machine': 'VARCHAR', 'cpu_size': 'BIGINT',
        'cpu_ours': 'BIGINT', 'cpu_others': 'BIGINT', 'cpu_free': 'BIGINT', 'cpu_ours_limit': 'BIGINT', 'cpu_ours_held': 'BIGINT',
        'mem_size': 'BIGINT', 'mem_ours': 'BIGINT', 'mem_others': 'BIGINT', 'mem_free': 'BIGINT', 'mem_ours_limit': 'BIGINT',
        'mem_cache': 'BIGINT', 'mem_tmpfs': 'BIGINT', 'mem_tmpfs_ours': 'BIGINT', 'swap_size': 'BIGINT', 'swap_ours': 'BIGINT',
        'swap_others': 'BIGINT', 'swap_free': 'BIGINT', 'cpu_wait': 'BIGINT', 'cpu_wait_ours': 'BIGINT', 'mem_wait': 'BIGINT',
        'mem_wait_ours': 'BIGINT', 'io_wait': 'BIGINT', 'io_wait_ours': 'BIGINT', 'read_ops': 'BIGINT', 'read_ops_ours': 'BIGINT',
        'write_ops': 'BIGINT', 'write_ops_ours': 'BIGINT', 'read_kib': 'BIGINT', 'read_kib_ours': 'BIGINT', 'write_kib': 'BIGINT',
        'write_kib_ours': 'BIGINT', 'net_size_kib': 'BIGINT', 'net_in_kib': 'BIGINT', 'net_out_kib': 'BIGINT', 'cpu_heat': 'BIGINT',
        'self_cpu_us': 'BIGINT', 'lost': 'BIGINT', 'bent': 'BIGINT', 'disk0_size_kib': 'BIGINT', 'disk0_free_kib': 'BIGINT',
        'disk0_busy': 'BIGINT', 'disk0_write_wait_us': 'BIGINT', 'disk0_read_kib': 'BIGINT', 'disk0_write_kib': 'BIGINT',
        'disk0_heat': 'BIGINT', 'disk1_size_kib': 'BIGINT', 'disk1_free_kib': 'BIGINT', 'disk1_busy': 'BIGINT',
        'disk1_write_wait_us': 'BIGINT', 'disk1_read_kib': 'BIGINT', 'disk1_write_kib': 'BIGINT', 'disk1_heat': 'BIGINT',
        'whole': 'BIGINT'
    }) where whole = 1
```

`tests/test_duckdb.py` compares this list with the header and runs the query on invented files, by hand, with the DuckDB of `tools/lake/parquet`
(nothing is downloaded; without the variables it skips):

    HWMETER=<hwmeter> HWMETER_UV=<uv> UV_CACHE_DIR=<cache> HWMETER_TEST_TMP=<folder> \
      python3 -I -B -m unittest discover -s tools/hwmeter/tests

**send.** Each line goes as one `measure.machine` to the collector that listens at SOCKET; the event has a figure only for a known column. Nobody there, or nobody who reads: the looks go on at the same times, the newest lines are dropped after about 64 KiB and counted in `measure.lost`. `starts` in `measure.source` is the UTC time in ms of the start, because this program keeps no count.

The collector may write `pace 100 SECONDS` and a line feed on the same connection: then the machine is looked at ten times a second, for at most 1,800 s. The last such line counts. The space of folders is still asked once a second, temperatures once a minute; ticks of the processor are 10 ms, so a single line at this pace is coarse.

Cost: at most 1% of a core at one line a second (`self_cpu_us` 10,000), 5% at ten (50,000).

Tests: `hwevent_test`, `hwsend_test`, `hwsend_fuzz`, `hwage_test` (with `fifteen_days`, `other_days` and `two_years`), `hwstore_test` (`the_days_are_words`) and `hwdisk_test` (`counters_alone_keep_the_space`).

## Foreign groups

`hwmeter others SECONDS GROUPS` finds which control groups outside the given ones use the most processor time and memory. It writes the heading and takes a baseline snapshot at once. The first report comes 60 seconds later, then one a minute, to stdout with tabs:

    time	group	cpu_mille	mem_kib

`time` is UTC in milliseconds, `group` is the path below `/sys/fs/cgroup`, `cpu_mille` is thousandths of a core over the time since the snapshot before it, and `mem_kib` is memory in KiB (`memory.current` without `active_file`, `inactive_file` and `slab_reclaimable`, the same as `print`). `SECONDS` 0 runs until SIGTERM or SIGINT. Exit code 0: done or stopped; 1: a clock or the output failed; 2: refused, with one line on stderr.

- **The minute.** Each snapshot is due 60 seconds after the one before it, so no report covers less than a minute. A late one covers more, and those after it move with it; nothing is caught up. `SECONDS` counts from the baseline and is looked at after each report, so 1 to 60 give one report and take a minute. A stop signal ends the wait at once, without another report.
- **Given groups.** The given paths (one to four, separated by commas, validated like `print`) and everything below them never appear. An ancestor of a given group is walked only to reach foreign branches and is never reported itself, because its counters include the given group.
- **Top five.** Each minute names at most 5 foreign groups with the most `cpu_mille` and at most 5 with the most `mem_kib`, highest first (ties by path). A group in both lists is printed once with both figures. Groups with value 0 or unknown are not ranked.
- **80% rule.** Processor time and memory are folded separately. Walking down from each foreign root, if one direct child holds strictly more than 80% of its parent's value, the parent is not named and its children are examined instead. Otherwise the parent stands for all groups below it.
- **Unknown values.** An empty field is unknown, never 0. A group that was missing in the previous snapshot or whose `cpu.stat` counter went back has an empty `cpu_mille`. A group that vanished before the second snapshot is omitted. A group without `memory.current` or `memory.stat` (or missing its cache keys) has an empty `mem_kib`.
- **Limits.** At most 512 foreign groups are read per snapshot, and paths must be shorter than 1,024 bytes. When more than 512 groups exist, the snapshot stops at 512 and writes a line `time\tmore than 512 groups; only 512 read\t\t`. When a group path is too long, it is skipped and the output writes a line `time\ta group path was too long; output incomplete\t\t`.
- **Refused.** Wrong argument count, invalid `SECONDS`, invalid `GROUPS` (same rules as `print`), or an own group not below `/sys/fs/cgroup`.
- **Privacy.** Names of groups can tell private things. The output is for files with mode 0600 on the machine itself and never goes into `measure`.
- **Not in it.** Ending anything, judging, alarms, network by group.

Tests: `hwothers_test`.

## Is the report right?

`hwcheck` is a second program: it does a known amount of work, and the report must agree within 5%.

    hwcheck burn KIND AMOUNT SECONDS [FOLDER]
    hwcheck judge LINES TRUTH

- `burn` prints one line of truth: `KIND START FULL END DID`. The times are UTC in milliseconds; from `FULL` on all of the work stands. `DID`
  is what it measured itself, not what was asked for. `cpu` is thousandths of one thread (1 to 1000), by the process's own processor time.
  `memory` is touched, `tmpfs` and `cache` are files in `FOLDER` (`.` when not given), each 1 to 512 MiB; `DID` is in KiB. `disk` writes
  1 to 512 MiB a second past the file cache, over and over into the first 64 MiB of a file in `FOLDER`; `DID` is in KiB a second. Each file loses
  its name as soon as it is open, so nothing stays behind, also after a crash.
- `judge` takes the lines that end in the 5 seconds before `START` off the lines between `FULL` and `END`, and prints one row per step.
  `cpu` is compared with `cpu_ours`, `memory` and `tmpfs` with `mem_ours`, `disk` with `write_kib_ours`; `cache` must leave `mem_ours` where it
  was. A missing second or an empty field in this time is bad. Exit code of both commands 0: good; 1: a bad step, or the work failed; 2: refused.

`check.sh inside IMAGE PROGRAMS FOLDER` runs the sampler and five steps of 20 seconds in a container with 2 threads and 1 GiB, and checks that
the sizes in the report are these limits and that the sampler itself needs at most 10,000 us of processor time a second. `PROGRAMS` is a folder
with both programs, `IMAGE` any local image with `sh` that can run them; nothing is downloaded. `FOLDER` lies on a disk; what is written there (at most 300 MiB) is deleted at the end. It is not run in CI: shared
machines are too noisy.

By hand, once after a change of the arithmetic, the sampler runs outside the container:

    check.sh outside IMAGE PROGRAMS FOLDER
    check.sh outside IMAGE PROGRAMS FOLDER /init.scope

The first run gives the sampler the group of the container, from `/proc/PID/cgroup` of its first process, and must be good. The second names a
wrong group and must be bad.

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

A limit above a container cannot be seen from inside. `hwread` has 66 KB and a snapshot under 3 KB: keep them as static data.
