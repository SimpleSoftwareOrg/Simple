# stepdisk: real files with a hand between the steps

For tests of a program that reads a file while another one writes it. `stepdisk` is `lib/io/posix_fs` on a folder of its
own, so the bytes, the opens and the errors are those of the production port. A test can act where another process
could:

- `stepdisk_at_step(disk, n, call)`: calls once, at the `n`-th step from now. Each look of the port at the size of an
  open file has two steps, one just before it and one just after it. `read_all` and `read_at` look once in each call,
  after the open and before the first byte, so every size probe and every read has two steps. `stepdisk_waits` says
  whether the step is still to come.
- `stepdisk_fail_sync(disk, n, call)`: the `n`-th sync from now calls first and then fails. What was written can be
  seen until then; `posix_fs` cuts it off after that.
- `stepdisk_say_longer(disk, bytes)`: every size is said that much too large, so each `read_at` that reaches the end of
  a file fails with `PORTS_KFS_E_IO`.

The folder is `stepdisk-` and the number of the process below `TMPDIR`, or below the current folder. One process has one
open `stepdisk` at a time; a process made with `fork` may go on using it. `stepdisk_close` removes the folder and up to
16 files in it.

No sync reaches the disk: it is about what another process sees, not about a loss of power. For that use `lib/sim/simfs`.
