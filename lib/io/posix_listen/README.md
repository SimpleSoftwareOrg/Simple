# lib/io/posix_listen

A loopback-only TCP listener with a fixed table of accepted connections, over a const seam. The contract is the
comment in `posix_listen.h`; the limits of one listener are below.

## Limits of a listener

Each listener holds two values: how many accepted connections it takes at once and the backlog it passes to `listen`.
`plis_init` sets 4 (`PLIS_MAX_CONN`) and 4 (`PLIS_BACKLOG`); a listener that asks for nothing else keeps them.
`plis_set_limits(listener, connections, backlog)` gives it other values, between `plis_init` and `plis_listen`:

| Value | Range | Outside the range |
|---|---|---|
| connections | 1 to 24 (`PLIS_ROOM_CONN`, the room in every `plis_t`) | `PLIS_ARG`, both values stay as they were |
| backlog | 1 to 64 (`PLIS_ROOM_BACKLOG`) | `PLIS_ARG`, both values stay as they were |

A value is never moved to the nearest one that fits. A NULL listener and one that listens are `PLIS_ARG` too. The values
stay over `plis_close` and a new `plis_listen`; `plis_init` sets 4 and 4 again. With every connection taken,
`plis_accept` is `PLIS_AGAIN` without a system call and the next client waits in the kernel's queue. The room is the same
for every listener: a `plis_t` is 128 bytes on a 64-bit machine, whatever its values. 24 is enough for 16 long streams
and 8 short requests. A connection takes its place until it is closed, also when its client is slow; leave its bit out
of `plis_wait_some` and it does not wake the others. `PLIS_WATCH_LISTENER` is the bit above
the last possible connection, `1u << 24`.

Waits: `plis_wait` watches the listener and every open connection. `plis_wait_some(p, watch, timeout_ms)` watches
the listener only with `PLIS_WATCH_LISTENER` and each open connection whose bit `1u << conn` is set, so a socket
the caller will not read now cannot make the wait return at once. With nothing to watch it makes one
`wait_readable` call with `n` 0, which means sleep the timeout; only this call passes `n` 0.

Tests: `conn_test`, `listen_test`, `fixed_test`, `waitconn_test`, `limits_test` on the scripted seam of `tests/kit.c`;
`real_test`, `waitconn_real_test`, `limits_real_test` over libc on loopback; `waitsome_test` (scripted) and `waitsome_real_test`
(half-closed socket) for `plis_wait_some`. `posix_listen_room_fuzz` compares the table of connections with a simple list.
