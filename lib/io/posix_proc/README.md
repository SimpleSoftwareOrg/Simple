# lib/io/posix_proc

Starts one direct child from an argument list and a fixed environment with no shell, over a const seam shaped
like `lib/io/posix_listen`'s: every OS call is a seam member taking `void *ctx` first and returning a value `>= 0`
or a negative errno. `pproc_sys_libc` is the real libc table; `pproc_sys_t` is the seam. The contract lives in
the names of `posix_proc.h` and in this file. Caller storage only: no allocation, no static mutable state, one
thread at a time per `pproc_t`, and `sizeof(pproc_t)` stays within 128 bytes.

## Preconditions

The host does not ignore `SIGCHLD` and does not set `SA_NOCLDWAIT`, descriptors 0–2 are open, and a start is made
from a thread that lives as long as the run: `PR_SET_PDEATHSIG` fires when the forking thread exits.

## Start

`pproc_start` takes an absolute `program` path, a NUL-terminated `argv` list, a fixed NUL-terminated
`name=value` environment list (nothing is read from or inherited from the host environment), an open directory
descriptor `cwd_fd` for the working directory, and `pproc_limits_t`. There is no PATH search, no word splitting
and no shell. The program, `argv[0]`, environment list and `cwd_fd` are validated first (`PPROC_ARG`).

Start uses `fork` then `execve`, not `posix_spawn`, because `posix_spawn` cannot set `PR_SET_PDEATHSIG` (the
parent-death signal that makes the kernel send `SIGKILL` when the parent dies). The caller with a scripted seam
can return 0 from its `fork` member: the child path then runs in the caller and returns once the seam's `exit`
returns; the real table's `exit` never returns. A simulated seam (`lib/sim/simproc`, #286) resumes as the parent:
when its `execve` returns a value above 0, nothing is written to the error pipe and `pproc_start` goes on as the
parent of that value as the child's pid; when its `exit` returns a value above 0 after the errno was written, it
does the same, and `pproc_start_poll` then reads that errno. The real `execve` returns only on failure.

Pipes are three `pipe2(O_CLOEXEC)` pairs (four with `pproc_start_with_input`): standard output, standard error,
the failed-exec error pipe, and optionally standard input. The parent makes each read end and any input write end
non-blocking (`fcntl(F_SETFL, O_NONBLOCK)`) and opens a pidfd (`pidfd_open`) where
the kernel has it; a negative `pidfd_open` means "no pidfd" and exit falls back to `wait4` with `WNOHANG`.
`cwd_fd`'s ownership stays with the caller. The parent's `setpgid(child, child)` treats `EACCES` and `ESRCH`
as success, because the child may already have joined its own group and run `execve`.

In the child, before `execve`, in this order:

1. clear the signal mask (`sigprocmask`) and set every handler to default. `sigaction` is skipped for
   `SIGKILL`, `SIGSTOP` and the two reserved real-time numbers 32 and 33, which cannot or need not be set.
2. `prctl(PR_SET_PDEATHSIG, SIGKILL)`.
3. exit when `getppid()` is no longer the parent's pid (captured with `getpid` before `fork`).
4. `setpgid(0, 0)`; the parent also calls `setpgid(child, child)`.
5. `fchdir(cwd_fd)`.
6. standard input from `/dev/null` or from the input pipe's read end; standard output and standard error to the
   write ends of their pipes.
7. the limits (below).
8. close every other descriptor, preserving 0, 1, 2 and the error-pipe write end: `close_range` on the spans
   around the error fd, else on `-ENOSYS` a `close` loop from `getrlimit(RLIMIT_NOFILE)`.

Any child failure before `execve` writes its errno (a fixed 64-bit value) to the error pipe and calls
`_exit(127)`. If `execve` returns it writes that errno and exits 127.

Start is two-step and every call is one non-blocking attempt. `pproc_start` forks, closes the parent's write
ends, makes the read ends non-blocking and returns `PPROC_OK` while the child may still be between `fork` and
`execve`; the error-pipe read end is kept in `error_fd`. `pproc_start_poll` reads that pipe once: `PPROC_AGAIN`
on `EAGAIN` or `EINTR`; end-of-file closes `error_fd` and returns `PPROC_OK` (the program is running); data
(the child's errno) or a read error means the start failed with that errno. A failed poll signals the group
`-pid` then the child `pid` with `SIGKILL`, reaps the child (`wait4`), closes every pipe and pidfd, resets the
`pproc_t` to idle and reusable, and returns `PPROC_ERR` with `pproc_error()` set. A child failure detected
before `pproc_start` returns (a setup call failed) is handled the same way with the child signalled and
reaped. On `PPROC_OK` from `pproc_start_poll` the child runs in its own process group (`pid == pgid`,
readable with `pproc_pid`) with non-blocking stdout/stderr read ends.

Every pipe, in the parent and the child, is made with `pipe2(O_CLOEXEC)` so no descriptor crosses `exec`.

## Limits

The child applies `setrlimit` with soft and hard equal, in this order:

- `RLIMIT_AS` from `memory_bytes`, only when non-zero;
- `RLIMIT_CPU` from `cpu_ms` rounded up to whole seconds, only when non-zero;
- `RLIMIT_NPROC` from `process_count`, only when non-zero;
- `RLIMIT_CORE` is always 0.

rlimits reach only the child and its children after fork. Three things they cannot express belong to a later
issue and need cgroups:

- memory of the whole process group (a shared account across children, and a memory cap that holds after
  `exec` of programs that map or reserve address space specially);
- a process count limited to only this child's tree (`RLIMIT_NPROC` counts every process of the host user);
- a CPU share or quota for the group (rlimits give a per-process CPU-time ceiling, not a share).

## Reading and exit

`pproc_read` is one non-blocking `read` from the selected stream: bytes (`PPROC_OK` with the count), end of
stream (`PPROC_OK` with count 0), or `PPROC_AGAIN` when the seam says `EAGAIN`, `EWOULDBLOCK` or `EINTR`.
Output is not buffered by the port; a short read is normal.

`pproc_poll_exit` is one non-blocking attempt: `PPROC_AGAIN` while the child runs, or `PPROC_OK` with
`pproc_exit_t` (exit `status` or death `signal_number`, plus `wait4` user and system CPU time in microseconds
and peak RSS in bytes). It observes the exit with `waitid(P_PIDFD or P_PID, ..., WEXITED | WNOHANG | WNOWAIT)`;
when the exit is seen it signals the group `-pid` with `SIGKILL` (ignoring `ESRCH`), then reaps the child with
`wait4(WNOHANG)`. Without a pidfd it observes with `P_PID` and still reaps with `wait4(WNOHANG)`. Once it
returns `PPROC_OK` the child has been reaped: no zombie is left. The result is remembered; later calls return
it without a seam call. `pproc_poll_exit` and `pproc_kill_step` accept a pending start (`error_fd` still open).
`pproc_close` (allowed after the exit is recorded) closes the pidfd, both read ends, any open input write end and
`error_fd` when it is still open through `close` and returns the object to its idle state; a run that never exited
is refused with `PPROC_ARG`.
`pproc_drop`, `pproc_drop_input`, `pproc_kill_ask` and `pproc_kill_now` do the work of `pproc_close`, `pproc_end_input` and
`pproc_kill_step` and give nothing back, for a caller that has nothing to do after them. `pproc_kill_now` sends both signals at once.
A signal that could not be sent stays in the object (`pproc_error`).

## Input

`pproc_start_with_input` starts the same way as `pproc_start` except that standard input is a pipe whose write end
the parent keeps in `in_fd` (non-blocking); `pproc_start_t` is unchanged so callers need not be edited.
`pproc_write(proc, piece, &written)` performs one non-blocking `write`: `PPROC_OK` sets `*written` to the bytes
accepted (often fewer than given, so continue after them); `PPROC_AGAIN` means the pipe is full or the call was
interrupted and nothing was written; `PPROC_ERR` sets `pproc_error()`, and on `EPIPE` closes the input pipe while
letting the run continue so its output and exit stay intact; `PPROC_ARG` rejects NULL, zero length, no run, a run
without input or an ended input. `*written` changes only on `PPROC_OK`. `pproc_end_input` closes the input pipe
once (`PPROC_OK`, then `PPROC_ARG`) so programs like `cat` see end of input. Both calls are allowed while the start
is pending and after the exit is recorded. After the exit `pproc_write` gives `PPROC_ERR` with `EPIPE` as soon as no
process holds the read end, and `pproc_end_input` still closes an open input and returns `PPROC_OK`. Write and read
in turns: a caller that only writes can wait forever because the child blocks waiting for its output to be read.
Always call `pproc_end_input` when done.

In `os/sys.c`, `s_write` guards against `SIGPIPE` by blocking it in the calling thread with `sigprocmask`,
checking whether it was already pending, draining it with `sigtimedwait` if this write returned `EPIPE` and it was
not already pending, and restoring the thread's signal mask. The process-wide `SIGPIPE` disposition is left
untouched because that belongs to the application, not a library. A program started at the same time from another
thread can hold a copy of the pipe open until its own `execve`.

## Kill

`pproc_kill_step(proc, now_ms, grace_ms)` never sleeps and sends only what is due at the caller's monotonic
time: the first step signals the process group `-pid` with `SIGTERM`; a later step at or after `start + grace`
signals the group with `SIGKILL`; after that, and before the grace, steps are `PPROC_OK` with no signal. If
`kill(-pid, signal)` fails with `ESRCH` the same signal is sent to `pid` itself. A step that
finds the leader already exited uses `waitid(P_PIDFD or P_PID, ..., WEXITED | WNOHANG | WNOWAIT)` to see
it without reaping, signals the group, then reaps the leader with `wait4` and records the exit. Signalling the
group before the leader is reaped means a signal never reaches a reused pid or process group. If a step has
already recorded the exit, later steps make no seam call. After `pproc_poll_exit` reports an exit, kill steps
also make no seam call.

Error codes: `PPROC_OK` done; `PPROC_AGAIN` nothing yet (would block, still running, interrupted read);
`PPROC_ERR` a seam call failed (its positive errno in `pproc_error()`); `PPROC_ARG` a NULL or invalid argument
or a call on an object in the wrong state, with no seam call and no state change.

## Real table

`pproc_sys_libc` is the real table in the exempt `os/` directory: `os/sys.c` uses `_GNU_SOURCE`, the
system headers and libc types, with the raw `syscall` only for `close_range` and `pidfd_open`. Target: Linux
5.9 or later (`pidfd_open` 5.3, `close_range` 5.9); on a kernel without pidfd the table returns
`-ENOSYS`/`-EINVAL` from `pidfd_open` and exit uses `wait4(WNOHANG)`. 64-bit ids and descriptors reach libc
through `pproc_int32_of`, which refuses values outside ±(2³¹−1) with `-EINVAL`.

## Tests

Scripted tests on the `tests/kit.c` seam (`pproc_kit_sys`) cover init and every seam failure path, failed
exec, would-block and short reads, running and exited polls, pidfd and fallback wait4, kill order and grace.
Real tests over `pproc_sys_libc` start `/bin/echo`, `/bin/cat` of a 1 MiB file the test writes under its own
temporary directory, and `/bin/sleep` with no shell anywhere; they read output whole, see exits, stop a
`sleep 60` with the kill step and check the group is gone and no zombie remains (`waitpid` gives `ECHILD`).
They read `/proc/<pid>/limits` of a running `/bin/sleep` for each limit, and run the test binary again through
`/proc/self/exe` in its spin mode to show a 1-second `RLIMIT_CPU` ends it with `SIGXCPU` or `SIGKILL`.
`tests/input_test.c` covers the input pipe, partial writes, `AGAIN`, `EPIPE`, error handling and cleanup on the
scripted seam; `tests/input_real_test.c` exercises 1 MiB through `/bin/cat` (normal and slow reader, plus empty
input), early exit with `/bin/false`, both input calls after a recorded exit, pipe backpressure with
`/bin/sleep 60`, the `SIGPIPE` guard and `/dev/null` versus pipe on `/bin/readlink /proc/self/fd/0`.
