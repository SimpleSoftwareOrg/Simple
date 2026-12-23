# apps/factory/disk

`factory-disk size SECONDS DIR...` reports the disk use of each folder within a time limit.
`SECONDS` is 1 to 3600 for each folder. Between 1 and 1,000 folders are allowed.
At startup it tries to set nice 19 and idle I/O class. Failure to do so is ignored.

Output is one line per folder on stdout:

`BYTES<tab>REBUILD<tab>ENTRIES<tab>NEWEST<tab>STATE<tab>DIR`

`BYTES` is the sum of `st_blocks * 512` for the folder and entries below it on the same device.
`REBUILD` is the part of `BYTES` inside folders that hold a regular file `CACHEDIR.TAG` whose first 43 bytes are `Signature: 8a477f597d28d172789f06886806bc55`.
`REBUILD` includes the tagged folder itself and everything counted below it, with the same share for second names.
A tagged folder inside a tagged folder counts once. `REBUILD` is never over `BYTES`.
A link, folder, pipe, short file or unreadable file named `CACHEDIR.TAG` is no tag.
`ENTRIES` counts the folder itself and every counted entry below it.
`NEWEST` is the largest change time (`st_mtime`) in whole seconds since 1970. Inside, `newest_us` has microseconds.
Bytes in `DIR` below 32 or equal to 127 are printed as `?`.
Links are counted as links and never followed. A missing or non-folder `DIR` prints `0	0	0	0	least:unreadable	DIR`.
Exit status is 0 when every line is written, or 2 for bad arguments or a write error.

## States

- `whole`: every entry was read and counted.
- `least:time`: the time limit was reached before the walk finished.
- `least:depth`: a folder was found below the 64-folder stack limit; it was counted but not entered.
- `least:unreadable`: an entry or folder could not be read or opened, or something else stood in its place a moment later. A folder that has vanished is no error.

When several states hold, the order is `least:time`, then `least:depth`, then `least:unreadable`.

## Brake

The clock is checked after every entry. Rests count toward the time limit.
After at least 20 ms of work, the walk rests for the time worked, or four times as long when `/proc/pressure/io` `some` `avg10` is 20 or more.
`disk_pace_parse_pressure_avg60` reads `avg60=` from the same `some` line using the same parser.
`disk_pace_set_high` lets a caller pick another pressure limit; 0 keeps 20.
Pressure is read at most once a second. One rest is at most 2,000 ms and never passes the time limit.

The test suite `disk_walk_brake` measures the rests of a whole walk with a made-up clock.

## Second names and reflinks

A non-folder with `st_nlink > 1` adds `bytes / st_nlink`.
No inode table is kept, so a file with several names counts about once across the whole tree (up to `st_nlink - 1` bytes less).
Measured one folder at a time, each folder gets its share.
A reflink copy shares blocks on disk but has separate inodes with `st_nlink == 1`, so each copy is counted in full.

## Watch

`factory-disk watch SECONDS LIST ROOT...` is described in `apps/factory/disk_watch`.

## Not covered

The flag values of `open` in `src/disk_walk.c` are those of x86-64, the only machine this is built for.
No test crosses onto another file system: that needs a mount.
That a replaced folder is noticed is tested on the open step (`disk_open_test`), not as a race in a whole walk.
