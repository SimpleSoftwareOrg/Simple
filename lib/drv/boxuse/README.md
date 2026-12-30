# boxuse: what one box used of processor, memory, disk and network

`lib/drv/boxuse` reads from the kernel what the programs in one control group (version 2) used. It starts nothing and writes nothing. All memory is
the caller's `boxuse` (about 36 KiB, so static data). The only call to the kernel goes through the table `boxuse_sys`; the real one is `boxuse_sys_libc`.

| Call | Does |
|---|---|
| `boxuse_begin` | checks the call and reads the counters at the start; false for a wrong call, such as a relative path |
| `boxuse_sample` | reads `memory.stat` once; as often as the caller likes |
| `boxuse_report` | reads the counters now and gives the figures since the start; may be called many times |

The caller gives the folder of the group, and for the network the path of a file like `/proc/net/dev` and the name of one card in it. The texts of the
config must live as long as the `boxuse`. An empty folder or network is allowed: its figures are unknown.

## Figures

The seven figures have the names and units of `lib/ds/demand`, and the same `unknown` (all ones). `known` has a bit for each figure that is known.

| Figure | From |
|---|---|
| `run_ms`, `space_kib` | the caller, who gives milliseconds and bytes; a value that is too large, such as `UINT64_MAX`, is unknown |
| `processor_ms` | `usage_usec` of `cpu.stat` |
| `memory_kib` | `memory.peak`, or the samples, see below |
| `disk_operations`, `disk_kib` | `io.stat`, reads and writes together, all disks added |
| `network_kib` | bytes received and sent of the card |
| `rest_kib`, the memory at rest | the middle one of the samples; of an even number the lower one |

- **A file that is missing, cut or in another form gives unknown, never 0.** So does a figure above its largest value, a counter that went back, and
  a counter that could not be read at the start.
- Parts of a unit are rounded up.
- The counters are differences between the start and now. A group that is used again does not carry old figures.
- **Network**: the file must still be there at the report. `/proc/PID/net/dev` goes with its process.

## Disks

The kernel counts the same bytes at a layer (`dm`, `md`, `loop`) and at the disk below it. Only a disk with hardware counts: one with a file
`/sys/dev/block/M:m/device/uevent`. A device without it is a layer and left out. When `/sys` tells nothing about a device, the disk figures are
unknown; also with more than 32 disks, and when a disk of the start is missing later. A network disk without hardware (`nbd`) counts as a
layer, so its use is missing.

## Memory

`memory.peak` is the highest value since the group was made, not a counter.

| Case | `memory_kib` |
|---|---|
| the peak was 0 at the start | the peak |
| the peak was higher than 0 at the start | the peak when it is higher now, else unknown |
| the peak is known, but within 5% of `memory.max`, and nothing was stopped for memory | the highest sample |
| the same, but without a sample, or with `memory.events` not readable | unknown |
| `memory.max` is not readable | unknown |

- A sample is `anon` + `shmem`. Near its limit a group is mostly full of files that the kernel keeps only because there is room; they are not a
  need. A sample does not see what happens between two calls, and leaves out the memory of the kernel itself.
- Only the limit of the group itself is looked at, not one of a group above.
- At most 64 samples are kept. When they are full, every second one goes, and from then on only every second new one is kept, so all times count the
  same. The highest one is never lost.

## Tests

| Test | Covers |
|---|---|
| `boxuse_figures_test` | a box with files copied from a running kernel, each file missing or cut, a group used twice, the largest values, wrong calls |
| `boxuse_disk_test` | layers, several disks, devices nobody knows, broken rows, too many disks |
| `boxuse_memory_test` | the table above, and the samples |
| `boxuse_sys_test` | the real files |
| `boxuse_fuzz` | random numbers against a second computation, and random text in every file |
