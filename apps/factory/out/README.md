# apps/factory/out

`factory-out` is the host side of a container's Unix socket proxy. It listens on one Unix socket, hands each
connection to its own `deskproxy` child, runs `PROGRAM` with its arguments, and exits with `PROGRAM`'s status.
It uses static memory only.

## Usage

```
factory-out --socket S --hosts H --log L --proxy P -- PROGRAM ARGUMENT...
```

The four options stand in this exact order. `S`, `H`, `L`, `P` and `PROGRAM` are absolute paths. `S` has at most
107 bytes, and `punix_listen` also requires the parent directory plus 6 bytes to fit in 107 bytes. At most 256
words follow `--`.

The socket is created with mode `0600`. An old stale socket at `S` is replaced through `punix_listen`.
At most 32 proxy children run at once. Any further connection, or a connection whose `fork` fails, receives
`HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n`, is closed at once, and is
counted as `busy`.

Each child resets its signal mask, sets `PR_SET_PDEATHSIG` to `SIGKILL`, exits `127` if `getppid` no longer matches
its parent, and closes every descriptor from 3 on before `execve`. No new process group is created, so a kill of the
group reaches all processes. Proxy children run `P --hosts H --log L` with the connection on descriptor 0 and
stdout and stderr on `/dev/null`. `PROGRAM` keeps the caller's environment, stdin, stdout and stderr.

`SIGTERM` and `SIGINT` sent to `factory-out` are blocked with `sigprocmask`, read in the loop with `sigtimedwait`,
and forwarded to `PROGRAM` once each. When `PROGRAM` ends, the listener closes, remaining proxy children receive
`SIGKILL` and are collected, `S` is unlinked, and the summary is written to stderr.

## Summary

After `PROGRAM` ends, `L` is read (at most 10 MB). When the log file is missing and `busy` is zero, stderr gets:

```
network: no connection was asked for
```

Otherwise stderr gets:

```
network: 14 let through, 3 refused, 0 busy
network: refused models.shop.example 2 not-listed
network: refused bad-name 1 bad-name
```

Up to 32 `(name, reason)` pairs are listed in first-seen order. Further refused lines are counted in
`network: refused N more`. Lines with `no-request` or neither `allowed` nor `refused` are ignored. Lines longer
than 256 bytes, or with a byte below `0x20` or above `0x7E`, are counted in `network: N lines not readable`.
A log that cannot be opened, stops with an error or is longer than what is read adds
`network: the log was not read to its end`: a count that is not whole says so.

PROGRAM writes to the same stderr. A reader that must trust the counts has to read the log file, not these lines.

## Exit codes

- `0` to `255`: `PROGRAM`'s own exit code.
- `128 + n`: `PROGRAM` was ended by signal `n`.
- `64`: bad command line. One usage line is written to stderr.
- `70`: start failure (signal mask, socket or `PROGRAM` `fork`), or `PROGRAM`'s end could not be read. One line is
  written to stderr, nothing stays running.
- `127`: child setup or `execve` failed.

## Signals and process death

| Killed | What follows, in order |
|---|---|
| the caller of factory-out | when the caller started it with the death signal, as `lib/io/posix_proc` does: factory-out ends, then PROGRAM and the proxies (`out_real/killed_caller_takes_all`) |
| factory-out | PROGRAM and the proxies end by their own death signal; the socket file stays and the next start replaces it (`out_real/killed_factory_out_takes_both`) |
| PROGRAM (the docker client) | factory-out closes the listener, ends and collects the proxies, unlinks the socket, writes the summary and exits with 128 + n (`out_loop/exit_codes_and_signals`, `out_loop/forward_term_once_and_kill_proxy`) |

The container itself is not a child of any of them. The factory removes it by its name.

## System tables

`factory-out` uses `pproc_sys_t`, `pproc_signals_t` and `punix_sys_t`, and no system call of its own.
