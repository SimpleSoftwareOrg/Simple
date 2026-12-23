# apps/factory/disk_watch

The command `watch` of the program `factory-disk` (`apps/factory/disk`).

`factory-disk watch SECONDS LIST ROOT...` watches free space and measures folders.
`SECONDS` is 0 to 3600. It is the least life. `SECONDS` 0 ends as soon as the list is done.
The program always ends after 3,600 s, or when its list is done and `SECONDS` has passed.
`LIST` is `none`, or 1 to 32 items joined by `.`, each `ROOT-NUMBER-LIMIT` or `ROOT-NUMBER-LIMIT-now`.
`ROOT` is 0 to 7, `NUMBER` is 16 lower-case hex digits (never zero), `LIMIT` is 1 to 3600 s.
Items ending in `-now` run first, in list order. Then the other items run, in list order.
Each root (1 to 8) is `PATH:FLOOR:DEPTH`, optional `:mount`, then optional `:-NAME` and `:!NAME` items.
`PATH` is absolute, up to 64 bytes, no empty, `.` or `..` part, no `/` at the end, and no `:`.
`FLOOR` is 0 to 100,000 GiB. `DEPTH` is 0 (free space only) or 1 (direct folders too).
`:-NAME` hides the name of a direct folder; the folder is still measured.
`:!NAME` leaves a direct folder out: it is never opened, has no line, and is `GONE` when `LIST` asks for it.
A folder deeper inside cannot be left out: leave out the direct folder around it.
At most 16 such names are allowed in all. Each name is 1 to 64 bytes without `/`.
Wrong words print one usage line on stderr and exit 2.

Output uses `lib/fmt/diskline`, one whole `write` per line, at most 60,000 bytes total.
Before a line that would pass 59,711 bytes (60,000 minus the longest `FREE` and `END` lines), it writes `END` with `done` 0 and exits 0.
Lines in order:

- `FREE` for each root at start, then after a 1 GiB move or state change (looked at every 60 s), carrying the root's `path` in both state 0 and state 2.
- `FOUND` for each direct folder of depth-1 roots, at most 256 lines and 24,000 bytes over all roots together.
- `SIZE` (`rebuild` as in `size`, `took_ms` with rests) or `GONE` for each item of `LIST` in order.
- `END` last with `root` (the number of the last root given), `folders` (count of `SIZE`, `FOUND`, `GONE`) and `done` (1 if all answered and every folder found has its line).

When there are more folders than `FOUND` lines, the rest is left out without a line and `done` is 0. Roots are read in the order given, so the last roots lose; put the important ones first.
`done` 0 while every item of `LIST` has its answer means: not all folders are listed.

A folder number is 64-bit FNV-1a over `PATH`, `/`, and `NAME`; 0 becomes 1.
Links, other devices, and folders that are another root are skipped.
If a root cannot be opened, its device changed, or `:mount` is not a mount point, it is unreadable.
Unreadable roots emit `FREE` state 2, no `FOUND`, no `GONE`, and no `SIZE` (`done` 0).
A root whose folders cannot be looked at gives no `GONE` either.
A root that returns with its first device is readable again.
If a folder's limit is cut by the 3,600 s life end, no `SIZE` is written and `done` is 0.
Hidden folders keep their number and are written with `hidden` 1 and no name.
Names over 48 bytes are cut to 48 bytes with `cut` 1. No path or name is written to stderr.
Output is polled every 60 s; hangup, error, or a failed or short write exits 1.
`SIGPIPE` is ignored.

## Pressure

`watch` reads the whole percent `avg60=` on the `some` line of `/proc/pressure/io`.
A missing file, another form, or a value over 100 counts as 0.
Before each item without `-now`, pressure 10 or more holds the item back.
The program does not look that folder up and does not measure it.
It waits in steps up to the next 60 s free-space look and asks again after each.
Waiting ends at `SECONDS`, not at 3,600 s.
If pressure is still 10 or more at `SECONDS`, the remaining items without `-now` get no line, `done` is 0, and exit is 0.
With `SECONDS` 0 there is no waiting: those items are left out at once.
Items with `-now` run at any pressure.
While pressure is 10 or more, their rests are four times the work.
