# roottimes: request times in the composition root

A part of the composition root (`lib/drv/root`). It puts [`lib/io/reqtime`](../../io/reqtime/README.md) between the parts of a program and gives
the rows their names. Nothing here can stop the server.

- A program wants it with `root_config.request_times`. The folder is `<dir>/times`, made with mode 0700.
- The line `REQUEST_TIMES=off` in the credentials file switches it off at the next start.
- It is off too when the world has no clock in microseconds (`root_world.micros`).
- Nothing is written while the disk is short of space.

| File | What it holds |
|---|---|
| `src/roottimes.c` | start, end, the turn and its parts |
| `src/roottimes_watch.c` | what is told by the exchanger, the outlet of `http.received` and the page server, and which connection it belongs to |
| `src/roottimes_name.c` | the name: the body gives the words, but only words of the program's own table or list are written |

Journal lines, once until it works again: `request times are not kept: the folder cannot be opened`, `... the file cannot be written`.

A page has no name when its first step already failed (503) or when it was refused before it began: the row says `page` and the status.
