# lib/io/qmp

Non-blocking Unix-domain socket client port for QMP over a const OS seam (`qmp_sys`).
Follows the seam pattern of `lib/io/posix_net` and `lib/io/posix_listen`.
No allocation, no threads, no hidden mutable state.

## Behaviour

Every call performs at most one non-blocking attempt and never blocks or raises `SIGPIPE`:

- `qmp_io_init`: binds caller storage (`qmp_io`, `qmp_io_config`) to a `qmp_sys` table and receive buffer. `qmp_io_init_real` uses `qmp_sys_libc`.
- `qmp_io_connect`: creates a non-blocking close-on-exec `AF_UNIX` stream socket and attempts one `connect`.
  - Returns `QMP_IO_OK` when connected immediately.
  - Returns `QMP_IO_AGAIN` on `-EINPROGRESS`; a later `qmp_io_connect` checks readiness with zero-timeout `poll(POLLOUT)` and `SO_ERROR`.
  - Returns `QMP_IO_OPEN` if already connected, `QMP_IO_ARG` for empty/overlong paths or embedded NUL, `QMP_IO_NET` on failure.
- `qmp_io_send`: one `send` with `MSG_NOSIGNAL`. Short writes return `QMP_IO_OK` with `*sent < len`. `-EAGAIN`, `-EINTR`, or `0` return `QMP_IO_AGAIN`.
- `qmp_io_recv_line`: extracts a buffered `\n`-terminated line (stripping `\n` and optional preceding `\r`), or performs one `recv`.
  - Lines longer than `out_cap` or `rx_cap` are refused with `QMP_IO_TOO_LONG` and never cut. Oversized lines are discarded up to `\n`.
  - Peer close returns `QMP_IO_CLOSED`; socket errors return `QMP_IO_NET`.
- `qmp_io_close`: closes the descriptor once and resets the receive buffer.
- `qmp_io_drop`: the same, and a connection that is not open is no fault.
- `qmp_port_recv_msg`: reads one line through any `qmp_port` and parses it with `qmp_parse_line`, distinguishing greeting, return reply, error reply, and event.
- `qmp_cmd_capabilities`, `qmp_cmd_abs_move`, `qmp_cmd_button`, `qmp_cmd_key`, `qmp_cmd_ups`,
  `qmp_cmd_screendump`: append a top-level `"id"` integer to the `lib/fmt/qmp` encoders.
- `qmp_parse_line_id` and `qmp_port_recv_msg_id`: parse a line and extract an optional top-level unsigned 64-bit `"id"`, rejecting malformed or duplicate ids.

## Limits

- Maximum Unix-domain socket path length: 107 bytes (`QMP_SOCKET_PATH_MAX`).
- Receive accumulation buffer capacity: caller-provided `rx_cap` (must be at least 1 byte).
