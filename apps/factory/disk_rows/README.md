# apps/factory/disk_rows

One row of the process driver for `factory-disk watch`: `factory-disk-watch` with environment `LC_ALL=C`.
Its words are `watch`, seconds from the request, list from the request, then fixed root words.
A request picks only the time and folder numbers, never a path.

Roots 0, 1 and 2 are always `WORK:0:1`, `WORK/runs:0:1` and `WORK/cache:0:1`.
Roots 3 to 7 come from `FACTORY_DISK_ROOTS`, up to 5 words joined by `,`, at most 1,024 bytes.
`disk_rows_beside` finds `factory-disk` beside `factory-scan`.
`disk_rows_build` runs `disk_watch_cli_parse` over the command, and rejects duplicate root paths.
With a `--dir` over 53 bytes the factory's own roots do not fit: a setting is refused, and without a setting the row has no root word, so the program ends at once and the watch is off.

`:-NAME` hides a folder name, and the folder is still measured.
`:!NAME` leaves a folder out, and the program never opens it, for example `/srv/disk:50:1:!private`.
Only a folder directly below a root can be left out.
