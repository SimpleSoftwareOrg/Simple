# factory-relay

`factory-relay` is the container end of a run's network. It listens on `127.0.0.1` and forwards raw bytes between
each TCP client and a Unix stream socket. It inspects nothing and logs nothing.

## Usage

```
factory-relay --port PORT --socket PATH
```

Arguments must appear in this exact order.

- `PORT` is digits only, no leading zero, in `1..65535`.
- `PATH` is absolute and at most 107 bytes.

Bad arguments print one usage line to stderr and exit with status 64.

## Behaviour

1. Bind `127.0.0.1:PORT` only with backlog 64. Failure prints one line to stderr and exits with status 70.
2. Fork after listening. The parent exits 0 at once so the caller knows the port is open. The child calls
   `setpgid(0, 0)` (the process library has no `setsid`) and maps `/dev/null` onto descriptors 0, 1 and 2.
3. Fork one child per connection, up to 40 active children. A further connection receives an HTTP `503` reply and
   closes at once. Ended children are collected with `wait4(-1, WNOHANG)`.
4. Each connection child closes the listener, connects to `PATH`, and copies bytes both ways with one poll loop
   and two static buffers of 16,384 bytes. A short write finishes before the next read of that side. EOF shuts
   down the other side's sending while the reverse direction continues. Any error ends both directions.
   Over TCP a client that is gone looks like one that has finished sending. The relay passes that on; the program
   behind `PATH` decides.
5. An unreachable `PATH` or failed connection fork replies with HTTP `503` and closes the client socket.
6. Socket sends use `MSG_NOSIGNAL` through the library seam tables so `SIGPIPE` does not end a child.

## Tests

- `factory_relay_options_test`: command-line limits and exit 64.
- `factory_relay_serve_test`: scripted listener, daemon fork, limit of 40, reaping, fork failure, unreachable path.
- `factory_relay_pump_test`: scripted 1-byte writes, `EINTR`/`EAGAIN`, half close, errors, 16,384 and 16,385 bytes.
- `factory_relay_real_test`: real Unix echo server, 1 MiB transfer with a second open connection, PID cleanup.
