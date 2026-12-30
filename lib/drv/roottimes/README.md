# roottimes: request times in the composition root

A part of the composition root (`lib/drv/root`). It puts [`lib/io/reqtime`](../../io/reqtime/README.md) between the parts of a program and gives
the rows their names. Nothing here can stop the server.

- A program wants it with `root_config.request_times`. The folder is `<dir>/times`, made with mode 0700.
- The line `REQUEST_TIMES=off` in the credentials file switches it off at the next start.
- It is off too when the world has no clock or no folder for it (`root_world.times`).
- Nothing is written while the disk is short of space.
- A program that listens leaves a `start`, one that ends in order a `stop`. A program that never served leaves neither.
- The version of a `start` is not known yet. The program reads its own file, opened before anything else, after its port is open: 64 KiB at the end of a
  turn in which no request is under way and nothing is due; an open connection that asks nothing does not count. After 30 seconds a piece is read at
  the end of every turn, so the version is known even when somebody always waits. The loop does not sleep between two pieces, so the whole takes a
  moment. A request that comes in just then waits for one piece, about 3.6 M instructions. When the file is read the row `version` follows. A program
  that ends before leaves its `start` all the same. An application that is loaded from a file will have its digest in the name of that file, so then
  this is only for the program that loads it.

| File | What it holds |
|---|---|
| `src/roottimes.c` | start, end, the turn and its parts |
| `src/roottimes_watch.c` | which connection a delivered `http.received` or a press of a page belongs to |
| `src/roottimes_name.c` | the name: the body gives the words, but only words of the program's own table or list are written |

Journal lines, each once until it works again: `request times are not kept: ` and then `the folder cannot be opened`, `the file cannot be written`,
`the file of this day is full` (its limit is reached, the next day has a new file) or `the folder is full`.

A page that was refused before it began has no name: its row says `page` and the status.
