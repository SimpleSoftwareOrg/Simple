# lib/io/tls_stream

A TLS 1.2 and 1.3 client over any byte transport, on the pinned mbedTLS. `tls_stream.h` says what it promises: which certificates are trusted, how it ends, which memory it takes.

## Tests

`tests/kit.h` is a pipe in memory to a TLS server for tests, with faults to order and a clock that is moved by hand. Its two sources are compiled into each test that uses it, because only a test may name that server.
The longest test is `split_test`: 2.76 s with sanitizers, the slowest of three runs, 2026-12-26, on a shared workstation with other builds running, not on the CI's machine. No test program may take more than 30 s with sanitizers on the CI's machine: cut it along its cases before that.
