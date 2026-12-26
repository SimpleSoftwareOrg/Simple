# lib/sim/uiline

Simulated screen connections that last as long as a session does: the system calls of `lib/io/posix_unix` over memory of
the caller. A program such as `lib/drv/uistream` listens on them without a change; the test plays the persons. A `uiline`
is about 1 MiB, so keep it in static storage.

Give `uiline_table()` and the `uiline` to `punix_init`. In a `hostsim`, pass the clock of the `hostsim` to `uiline_init`
and call `uiline_crash` from its `process_ended`; that covers a stop and a crash.

| A person | Effect |
|---|---|
| `uiline_connect` | a new number, never used again; refused when nobody listens at this path, full at 4 connections |
| `uiline_write` | all bytes or none: `UILINE_FULL` when they do not fit into the 128 KiB not yet read by the program |
| `uiline_take` | the next whole line without its end |
| `uiline_stop` | stops reading, or reads again; what the program sends stays in the ring until it is full |
| `uiline_close`, `uiline_reset` | the program first reads what was written, then sees the end or a broken connection |

When `uiline_take` gives no line, `len` says how much is there: `UILINE_SMALL` is the length of a line longer than the
room, `UILINE_NONE` and `UILINE_ENDED` the bytes of an unfinished line, `UILINE_ENDLESS` a full ring without a line end.

- **Places:** a connection keeps its place until both sides have closed it. So a person who closes and comes back at once
  may find it full until the program has had a turn.
- **Sending:** the program gets rid of as many bytes as fit into 128 KiB; with a full ring it is told to try again.
- **Pieces (R2):** with a seed other than 0 every read and every write of the program is cut to a random length from 1 to
  what was possible. The same seed and the same calls give the same pieces.
- **Time:** nothing here is planned ahead and no call of a person moves the clock. Only a wait of the program passes time, as
  in `hostsim_unix`: when nothing is ready, the shared clock moves on by the whole timeout.
- **Crash:** all connections end, lines already sent can still be taken, and the file of the socket stays. A new start finds
  it dead and replaces it.

Not as in Linux: a close with unread lines is an end and not a reset (use `uiline_reset`), a reset is told at every read and
not once, the program's own `connect` only probes and makes no connection, and `rmdir` does not look whether the folder is
empty.
