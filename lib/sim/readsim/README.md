# lib/sim/readsim: a simulated page reader

The other end of the serial line that `lib/drv/pageread` talks to, behind `lib/io/qmp`'s system calls (`qmp_sys`).
It is a test double: a test reads the question the driver sent and then queues the bytes of the answer.

| Call | Effect |
|---|---|
| `readsim_reset` | empties everything |
| `readsim_sys` | the system calls; their context is the `readsim` |
| `readsim_say`, `readsim_say_text` | queues bytes for the driver to read |
| `readsim_hang_up` | the reader is gone: reads answer end of file, sends fail |
| `readsim_asked`, `readsim_last_question` | the number of questions so far, the number asked last, its line |

Fields to set: `refuses` (no connection), `recv_chunk` and `send_chunk` (at most so many bytes a call). Closing the
connection drops the bytes not yet read, as the real line does while nobody listens.
