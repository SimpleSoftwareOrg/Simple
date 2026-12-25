# lib/sim/simproc

A simulated process world behind the seam of `lib/io/posix_proc` (`pproc_sys_t`), for deterministic tests of the
process driver (#287) and of the factory (#286, design `docs/process-driver.md` §5). `simproc_table()` is the
seam and a `simproc *` is its context: a `pproc_t` initialised with them starts, reads, waits for and kills
scripted children through the unchanged port, which cannot tell them from real ones. Caller storage only: no
allocation and no static mutable state. Time is the caller's monotonic clock port (a `simclock` in tests and in
`hostsim`); the world reads it and never moves it.

## Programs

`simproc_program_add` declares up to 16 programs by absolute path; a path and word pair is declared once. A program is
`{path, word, chunks, chunk_count, end, code, exec_error, end_ms, hold_ms, user_us, system_us, rss_bytes, ignores_term,
leaves_orphan, orphan_stuck, reads_input}`:

- `word`: NULL, or the start of an argument the child must have; the first declared program that fits is taken, so
  the one without a word comes last;
- `chunks`: `{at_ms, bytes, len, stream}` in order of `at_ms`, each 1 to 65,536 bytes on stdout (0) or stderr (1);
  times count from the child's `execve`; the bytes stay the caller's;
- `end`: `SIMPROC_EXITS` with status `code`, `SIMPROC_DIES` by signal `code`, or `SIMPROC_HANGS` until killed; an
  exit or death happens once every chunk is written and `end_ms` has passed;
- `exec_error`: when not 0 the `execve` of this program fails with that errno (the start is still counted);
- `hold_ms`: the pipes stay open that long after the end, as when a grandchild holds them;
- `ignores_term`: `SIGTERM` does nothing; `SIGKILL` always ends a child.
- `leaves_orphan`: when the parent dies while the child runs, its process group lives on as an orphan (as a
  shell's background job does), see "Parent death";
- `orphan_stuck`: no signal ends that orphan (a process stuck in the kernel).
- `reads_input`: when started with input, drains the input pipe at each settling and does not exit before the
  input pipe is closed. Without it the child never reads and its input pipe fills.

`simproc_sys_execve` is the table's `execve`, for a test that puts its own in front and passes the call on.
`simproc_starts(world, path)` counts the `execve` calls that named a declared program;
`simproc_starts_with(world, path, word)` counts those of one program.

## A start

`fork` returns 0, so the port's child path runs in the caller; until `execve` succeeds or `exit` is called the
world is in child mode and the child's calls (`setpgid`, `fchdir`, `dup2`, `setrlimit`, `prctl`, `close_range`)
change only the child being built: its stdout and stderr pipes, working-directory descriptor, limits and death
signal. `execve` copies argv and the environment (512 bytes each) and returns the child's pid, which makes
`pproc_start` go on as the parent (`lib/io/posix_proc/README.md`, "Start"). An undeclared path fails with
`ENOENT` and an `exec_error` with its errno: the port writes it to the error pipe and calls `exit(127)`, which
returns the pid, and `pproc_start_poll` reads that errno and fails, as on Linux. Pids start at 4,000 and are never
reused; the parent's pid starts at 1,000. Descriptors are numbered from 100, lowest free first.

## Children, pipes and reads

| State | Meaning |
|---|---|
| building | forked; the port's child path is running |
| running | writes each chunk once its time has come and it fits its pipe (65,536 bytes a stream); a chunk that does not fit holds the later ones |
| input pipe | 65,536 bytes; pieces of at most 4,096 bytes go in whole or return `EAGAIN`; `EPIPE` once the child is gone and `hold_ms` has passed; the first 512 bytes are kept in `input_text` and all accepted bytes are counted in `input_len` |
| ended | a zombie: `waitid` returns 1, `wait4` reaps it |
| reaped | reaped; its pipes can still be read; the slot is reused once its pipes are closed |

Every seam call that reads, waits, signals or forks first brings the children up to the clock. A read returns
bytes of one chunk; with seed 0 all of what is left of it (within the capacity), with any other seed
`1 + simrng_below(left)` bytes, so the same seed always splits the same way. With nothing buffered a read gives
`EAGAIN` while the child is building or running or less than `hold_ms` has passed since its end, and end of file
after. `kill(pid or -pid, signal)`: `SIGKILL` ends a running child, `SIGTERM` too unless it ignores it, other
signals do nothing; a reaped or unknown target is `ESRCH`. `wait4` without `WNOHANG` on a running child is
`ECHILD`: the world cannot block. `pidfd_open` gives a descriptor `waitid(P_PIDFD)` accepts; `no_pidfd` makes it
`ENOSYS`, and the port falls back to `P_PID`.

## Faults, seed and log

`simproc_fault_arm(world, {call, skip, error})` makes the `skip + 1`-th next call of that kind return `-error`
once (`PIPE2`, `FORK`, `EXECVE`, `READ`, `KILL`, `WAIT4`, `WAITID`, `PIDFD_OPEN`, `SCAN`, `WRITE`). The log keeps
the first 512 calls of `pipe2`, `fork`, `execve`, `exit`, `read`, `close`, `kill`, `wait4`, `waitid`, `pidfd_open`,
`scan` and `write` (input pipes only) as `{at_ms, target, result, call}`; `log_count` counts every one. The same
programs, seed and clock steps give a byte-identical log.

## Parent death

`simproc_parent_died` is the death of the process that owns the port: each building or running child that set
`PR_SET_PDEATHSIG` counts in `death_kills` (the port always sets it), any other in `orphans`; every child, pipe
and descriptor is then gone, and the next parent has `parent_pid + 1`. `hostsim` calls it through its
`process_ended` hook at a crash and at an exit.

## Capacities

| Resource | Cap | One past |
|---|---|---|
| programs | 16 | `simproc_program_add` false |
| child slots | 16 | `fork` `EAGAIN` |
| pipes | 64 | `pipe2` `EMFILE` |
| descriptors | 128 | `pipe2` / `pidfd_open` `EMFILE` |
| logged calls | 512 kept | counted in `log_count`, not kept |
| argv, environment | 512 bytes each | later words dropped, still counted |
