# lib/sim/qmpsim

Simulated QMP peer behind the `qmp_port` interface of `lib/io/qmp`.
No sockets, no allocation, no threads.

## Behaviour

`qmpsim_init` accepts caller-provided scripted steps (`qmpsim_step`) and a record buffer:

- `QMPSIM_STEP_LINE`: returns the line (stripping at most one trailing `\n` and preceding `\r`). Lines longer than the caller's `out_cap` return `QMP_IO_TOO_LONG` without touching `out_buf` or `*out_len`.
- `QMPSIM_STEP_AGAIN`: returns `QMP_IO_AGAIN` once.
- `QMPSIM_STEP_CLOSE`: marks the peer closed and returns `QMP_IO_CLOSED`. Subsequent receives return `QMP_IO_CLOSED` and sends return `QMP_IO_NET`.
- `QMPSIM_STEP_NET_ERR`: returns `QMP_IO_NET`.

Once all steps are consumed, `recv_line` returns `QMP_IO_AGAIN`.
Every accepted `send` byte is appended to `record_buf`; if full, extra bytes are dropped and `qmpsim_record_overflow` returns `true`.
Setting `max_send_chunk > 0` simulates short writes.
Setting `connect_result` to a non-OK value simulates connect failure.
`qmpsim_connect`, `qmpsim_send`, `qmpsim_recv_line`, and `qmpsim_close` expose the same operations for direct calls without `qmp_port`.
