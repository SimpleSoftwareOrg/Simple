# roottimes: request times in the composition root

A part of the composition root (`lib/drv/root`). It puts [`lib/io/reqtime`](../../io/reqtime/README.md) between the parts of a program and gives
the rows their names. Nothing here can stop the server.

- A program wants it with `root_config.request_times`. The folder is `<dir>/times`, made with mode 0700.
- The line `REQUEST_TIMES=off` in the credentials file switches it off at the next start.
- It is off too when the world has no clock or no folder for it (`root_world.times`).
- Nothing is written while the disk is short of space.
- In an exchange of the application (`lib/drv/rootswap`) the rows of the old one are written and the new one goes on with rows of its own. A connection that
  was open and had asked for nothing gets no row.
- A program that listens leaves a `start`, one that ends in order a `stop`. A program that never served leaves neither. Each
  has the first digits of the digest of the program file, which is read once at the start, and only when the application wants its times kept. An exchange leaves a
  `switch` with how long the requests waited and both applications; `ended` is `cut` when the application before came back.

| File | What it holds |
|---|---|
| `src/roottimes.c` | start, end, the turn and its parts |
| `src/roottimes_watch.c` | which connection a delivered `http.received` or a press of a page belongs to |
| `src/roottimes_name.c` | the name: the body gives the words, but only words of the program's own table or list are written |

Journal lines, each once until it works again: `request times are not kept: ` and then `the folder cannot be opened`, `the file cannot be written`,
`the file of this day is full` (its limit is reached, the next day has a new file) or `the folder is full`.

A page that was refused before it began has no name: its row says `page` and the status.
