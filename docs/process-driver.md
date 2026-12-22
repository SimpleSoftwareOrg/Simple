# Design note: the process driver's port, events and crash rules

> Status: design note for issue #284. No code, source, BUCK file or catalog is changed here. Existing paths and
> symbols are on `main`; `lib/io/posix_proc`, `lib/drv/proc` and `lib/sim/simproc` are the new packages mapped to
> #285, #287 and #286 below.

## 1. Events

The `proc` library catalog is the provisional nine-entry catalog of `docs/factory-events.md`, Decision 2
(`docs/factory-events.md:35-39`) and "Runs (`proc` library catalog, provisional for #284; `factory.run`)"
(`docs/factory-events.md:432-581`). The driver emits no other entry and adds no field:

- start requested from `factory.run`: `proc.start_wanted` (`docs/factory-events.md:434-458`) carrying the run
  identity `run_id`, the program by name (`program_bytes`, looked up in the driver's declared program table, §3),
  the arguments, `cwd`, `cred_ref`, and the limits (`wall_limit_ms`, `cpu_limit_ms`, `mem_limit_bytes`,
  `output_limit_bytes`, `output_limit_chunks`);
- driver answers: `proc.started` (`docs/factory-events.md:460-469`), `proc.output_stored`
  (`docs/factory-events.md:471-484`, carrying only run, stream, index, length and hash), `proc.exited`
  (`docs/factory-events.md:486-505`, carrying exit status or signal, wall time, user/system CPU time and peak RSS),
  `proc.killed` (`docs/factory-events.md:521-536`), `proc.timed_out` (`docs/factory-events.md:538-554`),
  `proc.unknown` (`docs/factory-events.md:556-568`), and provisional `proc.start_refused`
  (`docs/factory-events.md:570-581`);
- kill requested from `factory.run`: `proc.kill_wanted` (`docs/factory-events.md:507-519`).

`run_id` is the sole identity of a run and no event carries a PID (`docs/factory-events.md:60-61`). A PID, pidfd,
process-group id or cgroup name is local driver/port state and never enters the log. `proc.output_stored` carries
only the blob reference, length and hash; output bytes are never in an event. The catalog's fixed parts and tails
fit `EV_MAX_FIXED_BYTES = 256` and `EV_MAX_EVENT_BYTES = 65536` (`lib/rt/evcontract/evcontract.h:11-12`;
per-entry totals in `docs/factory-events.md:318-326`; layout rules in `lib/rt/evcat/README.md:19-30`).

Six things the driver needs are not in the note's event layout and live in driver configuration or state:

- **Declared programs and typed argument templates.** `proc.start_wanted` names a program from the app's table
  rather than carrying its path or fixed first arguments. The `args` part is NUL-terminated arguments (the change
  this note asks for at `docs/factory-events.md:456`; "Changes this note makes to the events note" (a)), each
  argument excluding `argv[0]` and the fixed templates; the driver refuses a mismatch between `arg_count`,
  `args_bytes`, the terminators and the row's typed slots as `bad_args`, and the row's slots constrain every
  per-run value (§3).
- **No `starts`/`request_seq` on `proc.output_stored`.** The driver correlates output by `run_id` in its active
  table and emits nothing for an unknown run; terminal events carry `request_seq` as the layout says.
- **No kill grace, drain grace or flush interval.** `proc.start_wanted` has `wall_limit_ms` but no grace for
  the driver's own timeout kill, no drain bound after exit and no flush interval; the driver gets configured
  defaults (§5, §6).
- **No `request_kind` source on a container found at restart.** A direct child's environment tag carries the
  request kind so a start-up `proc.unknown` fills `request_kind`; for a container found by the daemon row's list
  command the name carries no kind and `request_kind` is `0` (§4; change (j) below). `request_seq` is `0` for
  reason 2, as permitted at `docs/factory-events.md:61` and `docs/factory-events.md:565-567`.
- **No issue text in arguments.** Arguments carry only identifiers, unsigned integers and paths (§3); the task
  reaches the agent only as a file in the run's work tree, which the factory's module that prepares the work tree
  writes before the start, so no event field is needed for it (change (h); who creates the work tree stays open at
  `docs/factory-events.md:201`, OQ 17).
- **No stale `starts` answer.** A `proc.start_wanted` delivered not `again` whose `starts` differs from the
  host's current count cannot happen: the host redelivers outlets only as `again` (`lib/rt/evhost/README.md:372-383`),
  so a mismatch is a module defect and is refused `bad_args` without starting a child.

The provisional `proc.start_refused` entry is adopted, because `proc.unknown` must mean the child may have run
(`docs/factory-events.md:159-162`, OQ 9 Option A), and it keeps known not-started refusals distinct. Each stored
chunk also makes the blob driver push an `io.blob_stored` (`lib/drv/blobs/README.md:59-64`), so a `blobs` row
carries the driver's `stored_kind` in addition to the driver's `proc.output_stored` (§6).

## 2. Stored before started

The driver starts a child only after the request step group is stored and synced. The raw event file is synced
before any driver acts (`docs/architecture.md:585-586`, `docs/architecture.md:682-683`), and the loop guarantees
that every outlet a driver receives is stored and synced (`lib/drv/loop/README.md:133`). The driver validates and
copies a start request in `take`; it performs the spawn in its turn, never in `evhost_open` or before the
request's `seq` is durable.

A delivery with `again` true is never performed (`lib/drv/loop/README.md:100-104`). `proc.start_wanted` delivered
`again` is answered `proc.unknown` with `reason = 1` (`delivered_again`), `request_seq = delivery.head.seq`, and
`request_kind = delivery.head.kind`; it is never validated into a child. `proc.kill_wanted` delivered `again` is
answered the same way and no signal is re-sent (`docs/factory-events.md:65-67`). Within one run the loop already
drops a repeated `(system, seq)` delivery (`lib/drv/loop/README.md:88`), and a spawn that fails before `exec` is
`proc.start_refused` (`reason = 4`); once `proc.started` is possible the child is not started a second time.
An answer held for space is retried through the inlet and may be lost on a crash, which the owning pure module
settles at `rt.started` (`lib/drv/loop/README.md:133-136`, `lib/rt/evhost/README.md:372-383`).

A start refused for `at_limit` (reason 1) gets no `run.verdict`: the run is withdrawn and its task stays
`queued` ("Changes this note makes to the events note" (d), (f)). A review or check run refused at `at_limit` is
requeued too (change (i) below). A refusal frees no slot. A slot is freed only on a terminal `proc` event or at
`rt.started` in the pure run module (#290), and in the driver only after the terminal event and the child is
confirmed gone (for a daemon row, after the list command no longer shows its container, §4, §6); `factory.run`
and the driver therefore keep the same count.

## 3. Declared programs

Allowed programs are application data, not event fields. The driver configuration contains a fixed table of rows
`{name, absolute path, ordered argument templates, container-command marker, explicit environment name=value
pairs, untrusted flag, credential option, runtime flag, fixed nproc limit}` (the generic word `untrusted`
replaces "agent flag"). Rows are checked at start (driver init and the application's start check): names are
unique and 1..64 bytes; paths are absolute, lie outside any directory a child can write, and contain no NUL or
control byte; templates are well formed and within the argument cap; every fixed literal, slot kind, slot source
and slot character is valid; environment names and values are fixed text in the row and well formed; the
container-command marker points at a valid position. There is no shell or PATH search. The per-start lookup
matches `program_bytes` to a row; an unknown name is `proc.start_refused` (`reason = 2`, `program_not_allowed`).

A row is an ordered list of argument templates. A template is fixed text with zero or more typed slots inside
it, for example `--name=<identifier>` or `<path>:/work`; all parts of one template join into one argument. Fixed
literals are separate templates. The slot types are:

- an **identifier**: starts with a letter or digit, never `.` or `..`, then letters, digits, `.`, `_` and `-`
  (so a leading `-` is impossible);
- an **unsigned integer**: decimal digits only, no sign;
- a **path**: letters, digits, `/`, `.`, `_` and `-` only, therefore never `:`, `,`, `=`, newline or a control
  byte; no `.` or `..` segment; always passed absolute; resolves inside the work root.

A slot may be filled only from a declared source: `task_id`, `run_id`, `corr_id`, `priority`, the instance key
and the run id may fill identifier or unsigned-integer slots as the row declares; paths under the work root may
fill path slots. `repo`, `branch` and `issue_ref` reach the agent in the task file, and the identifier type
refuses the `/` that real repository and branch names contain. Arguments never carry issue text: no
text slot type exists. The event's `args` tail holds only the values of the row's request-filled slots, one
NUL-terminated value per slot, in the row's order; driver-filled slots (the instance key, `run_id`, the work
tree, the limits) are not in it. The run module fills the tail; the driver checks each value's type against the
row. There are no repeated slots: a row has a fixed list of slots, and `arg_count` must equal the row's number
of request-filled slots. A credential option exists only on rows that are not `untrusted`. `spec` stays a blob and
`cred_ref` never enters arguments.

The image and every subcommand and runtime option are fixed text in the row. The row marks where the container's
own command begins; after that mark only fixed text and typed slots appear, and no end-of-options marker is
relied on there (for a container runtime the image itself ends the runtime's options, so everything after it is
the container's argument vector, judged by the harness, not by the runtime). No slot may stand before or at a
position where the program parses a subcommand; every subcommand is a fixed literal. No slot type can start a
second process: there is no shell, so `;`, `|` and `$()` are inert.

The factory's container command written as one row (`‖` marks where the container's own command begins):

```
<runtime> run --rm --name=<instance>-<run_id> -v <run_dir>:/work -w /work
--memory=<mem_limit_bytes> --ulimit=cpu=<cpu_s>:<cpu_s> --pids-limit=<fixed-uint> <image>
‖ <harness-fixed> <identifier> <uint>
```

`run`, `--rm`, `-v`, `-w`, `--pids-limit=<fixed-uint>`, the image and the harness are fixed text;
`<instance>`, `<run_id>` are driver-filled identifiers; `<run_dir>` is the run's work tree, the directory behind
the `cwd` handle, which the work-tree step creates under the work root, not an empty directory the driver
creates; the driver fills both limit slots (memory and CPU time) from the start request's own `mem_limit_bytes` and
`cpu_limit_ms`, and the request does not carry a limit twice; `<cpu_s>` is `ceil(cpu_limit_ms / 1000)`, the
CPU-time limit in whole seconds, rounded up. The CPU-time limit holds per process, not per run, so
`cpu_limit_ms` bounds each process of the run, not their sum. Any CPU share is fixed text in the row. The only
directory ever mounted into a container is that run's work tree: every component above it is owned by the host
user and is never mounted into any container, and nothing but that one directory is mounted, so nothing an
earlier agent left can redirect a mount. A runtime row
for an untrusted program that does not declare both the CPU and memory integer slots is refused at start. For an
`untrusted` row, a `mem_limit_bytes` or `cpu_limit_ms` of `0` never means "no limit": the row carries its own
default as fixed configuration, and `0` selects that default; the start check refuses an `untrusted` row
without one. The limits of the direct-child kind (rlimits) do not reach the container. Rows for agent runs and
check runs are `untrusted` and have no credential option at all, as the events note's Decision 10 requires
(`docs/factory-events.md:87`); how an agent reaches a model without holding a credential is Decision 10's
subject, and this note adds nothing to it.

The task file is written into the work tree by the factory's own module that prepares the work tree (the
work-tree step of the events note's open question 17, `docs/factory-events.md:201`), before that module asks
for the start. Arguments carry no task text.

The fixed templates and the per-run arguments are at most 65,536 bytes together; the per-run cap is derived per
row as 65,536 minus the row's fixed templates and is also bounded by the event's `args_bytes` maximum of 64,976
(`docs/factory-events.md:456`), with `arg_count <= 256`. Fixed templates over 4,096 bytes, a total over 65,536
bytes, an argument over the derived cap, or a malformed slot is `proc.start_refused` (`reason = 5`, `bad_args`).
Arguments are built directly as `argv = [declared path, template arguments...]` and passed to `fork`
(or a `clone` sharing memory until exec) followed by `execve`; no `/bin/sh`, word splitting or globbing runs
(`lib/io/posix_listen/posix_listen.h` is the seam shape, not a shell).

The child's environment is built only from the row's explicit `name=value` pairs plus the restart tag (§4); no
value is read from the host's environment and nothing is inherited. The start check covers both environment names
and their fixed values. No credential is ever placed in arguments, in the child's environment, in an event or in
a log. A credential reaches a container only as a file path that the container runtime reads, and the program row
names the runtime option that takes that path; the driver resolves `cred_ref` outside the event model to that
path and inserts it only in the declared option, never the credential bytes. `cred_ref` must be empty for an
`untrusted` run (`docs/factory-events.md:84-88`, Decision 10). This protects against other users, events, logs,
replay and process listings. It does not protect against another process of the same host user, which can read
that file and can read a container process's environment. Whether agent runs execute under a separate host user
is **proposed, open for the maintainer**: run untrusted agent runs under a separate host user or always in a
container (§"Questions only the maintainer can answer").

`cwd` stays a work-tree handle in the event (`docs/factory-events.md:454`); the driver configuration declares a
work root and resolves the handle to a directory inside it, checked after resolving links (`openat2` with
`RESOLVE_BENEATH`, then `fchdir` in the child), and refused otherwise with `proc.start_refused` (`reason = 3`,
`bad_cwd`). A raw absolute path, `..` or a symbolic-link escape is refused before spawn.

For a direct child the driver sets `RLIMIT_AS` from `mem_limit_bytes` when non-zero, `RLIMIT_CPU` from
`cpu_limit_ms` when non-zero, `RLIMIT_NPROC` from the row's fixed `nproc_limit` when non-zero, and pins
`RLIMIT_CORE = 0` (#285). The request has no process-count field (`docs/factory-events.md:447-451`), and
`RLIMIT_NPROC` counts every process of the host user rather than only the child's, so its value is row policy.
`RLIMIT_AS` breaks Go binaries such as container runtimes and limits only the runtime client; a container row
therefore passes its CPU and memory limits through the declared integer slots (§4, #292).

## 4. Naming children

The instance key is a 16-character identifier of letters and digits only, created once per app instance and kept
in the app's own state directory, written only when absent. It is therefore the same across restarts of one app
and different between apps on one host, and it is never in an event. The start-up sweep and the daemon row's
list command look for that key.

A direct child runs in its own process group and is started with `fork` (or the `clone` form that shares memory
until exec) followed by `execve`, not `posix_spawn`, because `posix_spawn` cannot set the parent-death signal.
In the child, before `execve`: its signal mask is cleared and handlers are reset to default (`sigprocmask`,
`sigaction`); `PR_SET_PDEATHSIG` is set; the parent id (`getppid()`) is checked and the child exits if the
parent is already gone; it enters its process group and `fchdir`s to the resolved `cwd` handle. Its standard
input is `/dev/null`, its standard output and error are non-blocking pipes opened with `pipe2(O_CLOEXEC)`, and
every descriptor other than those is closed (`close_range`, else `closefrom`). Every pipe the driver creates is
opened with
`pipe2(O_CLOEXEC)` so one child's pipes cannot reach the next, and `SIGCHLD` is not ignored. A failed `exec` is
detected through a close-on-exec error pipe and reported as `proc.start_refused` (`reason = 4`) before any
`proc.started`. Direct children are held by process-descriptor handles (`pidfd`) where the platform has them, so
a signal can never reach a reused id; elsewhere the driver checks the tag before signalling. A group is signalled
before its leader is reaped (`waitid` with `WNOWAIT`, signal the group, then reap), so `kill(-pgid)` never reaches
a recycled group.

A direct child also carries the environment tag `SIMPLE_PROC_TAG=<instance>:<request_kind>:<run_id>` so a new
process can find children of a dead one. The tag shows the instance key to the child, which can rewrite or forge
it; the tag's `request_kind` is a wiring-dependent kind that may change across a rebuild, which is harmless because
the event is ignored after `run.lost` (`docs/factory-events.md:72`). At driver start, before the loop runs, the
driver asks its port for live children carrying `<instance>:`, groups them by run rather than by process, signals
each run's process group `SIGTERM`, waits the direct-child grace on the monotonic clock, sends `SIGKILL` to
survivors, and then watches the `pidfd` (or polls) until each is gone for a bounded time. The sweep's cap counts
runs (process groups or container names), never processes: `PROC_SCAN_MAX` is 64 distinct runs, because 64 is
far above the 4 run slots yet keeps the static scan table small; the scan stops
each run's group as it is found, and a full table refuses the start rather than truncating silently. These
orphans are **stopped**, not reaped: after the host dies they are init's children, not ours, so a new process can
only watch them disappear. A failed stop refuses the start rather than leaving a survivor that can break the
concurrent-run cap, and the operator line names the run and process that would not die (owner question 5 below).
The driver records one `proc.unknown` (`reason = 2`, `driver_lost_child`, `request_seq = 0`, tag's
`request_kind`) per old run and pushes them on the first turn after the host is open, before any new child may
start (`docs/factory-events.md:76`).

A program that hands its work to a runtime daemon (a container runtime) is outside the process group, the tag,
the limits and the resource figures. Such a daemon row runs the runtime client attached in the foreground, never
detached, so its standard streams and its exit status are the container's. It declares: a name slot filled by the
driver from the instance key and the run id, never from the request; the CPU and memory integer slots of §3; the
runtime client's own reserved exit codes as fixed integers (for example 125 to 127), which the driver reports
unchanged as a non-zero `proc.exited` and never interprets as a timeout or a signal; a stop command row; and a
list command row. The name carries no request kind, so a container found by the start-up sweep records
`request_kind = 0` (§1; change (j)). The list row includes stopped containers not yet removed. The list
command's output is one container name per line, matched by the prefix `<instance>-`, including the separator,
so key `ab` never matches `abc-`; the output buffer is 8,192 bytes, and when it is full the start is refused;
reading that output is framing, which `docs/architecture.md:747` allows.

The stop and list commands are rows too, run as helper children outside any run slot through the same #285 port.
Helpers have their own cap `PROC_HELPERS_MAX` 4 at once (one per run slot, because four matches `PROC_RUNS_MAX`
and bounds helper state; a helper past the cap waits for a turn), their own timeouts and their own failure
answers. A list helper's timeout is 5,000 ms, because a busy daemon needs time to answer while a hung helper
cannot hold a slot forever; a failed or
timed-out list leaves presence unknown, so the driver treats the container as still present, keeps its slot
busy, reports an operator line and retries on its next timer, which is 1,000 ms, because one second bounds how
long a dead or removed container goes unnoticed while costing one helper turn per second; at the start-up sweep
a failed list (for example the runtime daemon is down) also refuses the start. A stop helper is a row whose
integer slot carries the request's kill grace
(`proc.kill_wanted.grace_ms`, or the direct-child default when the stop comes from the wall limit) up to a
maximum the row declares; the driver waits that timeout plus a fixed 2,000 ms margin, because the runtime client
needs bounded time to finish after its own timeout. A failed or timed-out stop
kills the helper and falls back to the direct-child `SIGTERM`/`SIGKILL` ladder on the client's process group;
after a failed stop the driver runs the stop again on each list timer, up to 3 times, because three retries
cover a container still stopping past one runtime timeout without holding the slot indefinitely. After that it
reports the run on the operator line and keeps the slot busy, as for a child that survives the last kill. A
run's slot is freed only when the list command no longer shows its container, not when
the client exits. Resource use for a daemon run is unknown and written as zero in `proc.exited`, `proc.killed`
and `proc.timed_out`, which cannot be told apart from measured zero. The scan seam has three calls: list named
entries into a caller table of at most `PROC_SCAN_MAX` 64 distinct run names, stop one entry, and watch one entry
until gone; no scan call allocates. Whether the environment tag is enough against a hostile child, or a control
group is required, is **proposed, open for the maintainer**: use a control group where available, the tag
otherwise; a cgroup needs a delegated directory, which is a deployment prerequisite.

**What #292 built instead of daemon rows.** The factory runs a container as an ordinary row of the process
driver. The row `docker` is `docker run --rm --init --name=<prefix>-<run_id> ... <image> <command>`, attached in
the foreground, and the row `docker-kill` is `docker kill --signal=KILL <prefix>-<value>`. Both are built by
`apps/factory/container` from the app's container settings (the `run` modules take the same names from
`systems/factory_work/run/run_names`). The driver has no daemon rows, list
helper or helper cap. A stop is the module `run.container`: it sends `proc.kill_wanted` for the run and starts
`docker-kill` as a second run through `run.wanted`, and the run ends `proc.killed`. The daemon removes the
container (`--rm`) when it ends. The helper is a stop helper of `run.keep` (its run id has bit 63 set) with its own
room of four on top of the four ordinary runs, and the factory sets the driver's `run_limit` to 8, so a stop always
has a child slot for `docker kill`. Finding containers left behind by a restart is #291.

## 5. Waits, deadlines and simulation

On `main` the loop has no descriptor wait set. A driver is `{take, idle_ms, turn, busy, inlet}`
(`lib/drv/loop/drvport.h:33-40`), receives `drv_turn {wait_ms, away_ms, starts, accept, low_space}`
(`lib/drv/loop/drvport.h:12-19`), and only the last driver (the socket driver) may block up to `turn->wait_ms`
(`lib/drv/loop/README.md:20-46`, `lib/drv/loop/README.md:106-107`); `drvloop_wait_ms` is the least driver
`idle_ms` capped at 1,000 ms (`lib/drv/loop/drvloop.h:10`, `lib/drv/loop/README.md:42-46`), and the root keeps the
socket driver last (`lib/drv/root/README.md:15`, `lib/drv/root/README.md:108-109`). #266 is not on `main`.

What `lib/drv/proc` needs from #266's wait set, none of which is described as built:

- registration of non-blocking stdout/stderr read fds, child-exit handles (pidfd where #285 provides one, else
  exit is found by a turn/timer with `waitpid(WNOHANG)`) and helper-child exit/list fds, owned by the driver and
  with a per-fd watch mask so a driver can stop watching a pipe while a held inlet stops its reads without
  spinning;
- capacity for the run pipes and exit handles (`2 * PROC_RUNS_MAX` pipe fds plus `PROC_RUNS_MAX` exit handles,
  12 at 4 runs) plus the helper children, or a documented subset/wakeup rule;
- one wait across all drivers' sets with the least driver `idle_ms` as timeout, waking the process driver by its
  turn for readable pipes, exited children, and its next timer (flush, wall limit, kill grace, drain grace,
  helper timeout);
- no wake from this driver while it has no runs, no pending start/answer and no held inlet: `idle_ms` returns
  `UINT32_MAX` and it registers no watched descriptor, so it contributes neither work nor a timeout.

While `drv_inlet_holding` is true the driver retries the inlet first and starts nothing new (D22,
`lib/drv/loop/README.md:106-107`) and stops pipe reads; a held inlet is separate from the blob-store answer below. A
refused `blobs_put` holds that stream's full buffer and stops reading its pipe until a put succeeds (§6; Decision 9
at `docs/factory-events.md:82` as replaced by #288). `take` holds at most `PROC_RUNS_MAX`
pending starts (one per run slot) before a turn; a further start is answered `proc.start_refused` (`reason = 1`,
`at_limit`). Until #266 lands, #287 can use a short `idle_ms` with non-blocking polling while runs are live; it
still never wakes the loop with no runs.

The driver's timers count monotonic milliseconds from `ports_clock_t` (`lib/base/ports/ports.h:38-50`), supplied
by `simclock` in simulation (`lib/sim/simclock/simclock.h:1-15`): wall time from spawn to terminal, the kill
grace, the drain grace and the output flush interval (§6). The wall-time limit is enforced by the driver and
answered by `proc.timed_out`, because process isolation needs a local safety net even if the host stalls and the
issue asks for `timed out` (`docs/factory-events.md:136-139`, OQ 4 Option A); the pure module keeps its tick
deadline for recovery. The graces are separate, each with its own reason:

- **direct-child kill grace:** `proc.kill_wanted.grace_ms`, or the configured default **5,000 ms**, proposed,
  open for the maintainer: the time a well-behaved child gets to flush and exit after the first signal;
- **daemon stop wait:** the stop row takes the request's kill grace (`proc.kill_wanted.grace_ms`, or the
  direct-child default when the stop comes from the wall limit) as its timeout, through an integer slot, capped
  by a maximum the row declares; the driver waits that timeout plus the 2,000 ms margin, decided because the
  runtime client needs its own timeout and a bounded time to finish after it;
- **drain grace after exit:** its own configured value **1,000 ms**, proposed, open for the maintainer: bytes
  already written to the pipes are local to drain, and a grandchild that holds a pipe open must not delay the
  terminal event.

`deadline_us` is wall-clock data and decides nothing, as in the HTTPS driver (`lib/drv/https/README.md:57`). A
wall-limit kill is answered by `proc.timed_out`; a requested kill by `proc.killed` with the request's reason and
grace; a spontaneous exit by `proc.exited`; only one terminal event is emitted per run and it follows the drain
(§"Turn order" below).

Resource use comes from `wait4`, because a `pidfd` wait gives no rusage: `user_time_us`, `sys_time_us` and
`max_rss_bytes` are the child's `wait4` rusage; for a runtime-daemon row they are unknown and written as zero.
CPU time, address space and process count are kernel rlimits from #285 and show up as an exit status or signal
in `proc.exited`, not as `proc.timed_out`.

Turn order and race: in each turn the driver first retries a held inlet and any pending `kill_wanted`/wall-limit
ladder (signals sent, timers evaluated), then reads and stores output, then observes child exit and resource use,
then drains output, and only after the drain emits the single terminal event. If an exit and a due timer or kill
fall in the same turn, the cause decided first in that order wins: a requested kill in progress answers
`proc.killed`, a due wall limit answers `proc.timed_out`, otherwise a natural exit answers `proc.exited`; the
first terminal event closes the run and later observations change nothing. When a natural exit status wins the
race as a kill, `proc.killed.signal` is `0`; if a signal ended the child during the kill, it holds that signal.
A kill for an unknown or finished `run_id` is refused: no signal is sent and no event is emitted, so it changes
nothing. Output still open after exit is drained to end of file or for the drain grace; a stream is marked
truncated only when that grace ends before end of file. A child that ignores SIGTERM escalates to SIGKILL at the
grace; a child that survives SIGKILL (stuck in uninterruptible sleep) is reported through the driver's operator
line and its slot is kept busy, never silently freed, until the `pidfd`/poll observes it gone. A clean host stop
runs the same ladder before exit rather than leaving children to the next start's sweep, because the runs end as
`run.lost` either way and only the timing differs.

The pure run module (#290) counts its deadline in `clock.tick` seconds left, lowering by `1 + missed` per tick
stopping at 0 (`lib/mod/clock/catalog/README.md:17-29`, `lib/mod/clock/catalog/clock_catalog.h:11-16`,
`lib/mod/outcall/README.md:99-107`), sized to the wall limit plus driver grace plus one tick so `proc.timed_out`
can normally arrive first; a run with no outcome at `rt.started` becomes unknown and is never started again.

`lib/sim/simproc` (#286) implements the #285 seam and provides the deterministic world: a script per declared
program with output chunks `{stream, at_ms, bytes}` at monotonic times, an exit status, a death signal, or hang
until killed; faults for a failed start, a failed pipe, a child dying by signal, a grandchild holding the pipe
after exit, a child ignoring SIGTERM, a child surviving SIGKILL, a recycled PID during the scan, for daemon rows a
list or stop helper that fails or hangs and a client that dies while its container runs, and a held inlet; a
stable instance key across a simulated restart; a seeded generator (`lib/sim/simrng/simrng.h:1-6`,
`lib/sim/simrng/simrng.h:18-19`) and `simclock` virtual time, so the same seed and scripts give the same seam
calls at the same virtual times. Its pipes have bounded buffers and remove readiness while backpressured; its
named-child table survives a simulated process death (including a dead host's children under its instance key) so
#291 can be tested. `hostsim` drives `simproc` in place of the real port and can crash the app at every write
point, including every `simproc` step, reviving with the same simulated files and process table, like the
existing `simfs` `DIE` fault (`lib/sim/hostsim/README.md:118-120`, `lib/sim/hostsim/README.md:145-146`,
`lib/sim/simfs/README.md:15-33`).

## 6. Capacities

Static memory gives every table a declared cap and a defined answer when full (`docs/architecture.md:325-334`).
Values are defaults tunable at init (`AGENTS.md:11`).

| Resource | Cap | At the cap | One past |
|---|---|---|---|
| Runs at once (`PROC_RUNS_MAX`) | **4** active runs (**proposed, open for the maintainer**, OQ 8 revised below) | 4th run starts normally | `proc.start_refused` (`reason = 1`, `at_limit`); no child; the run gets no `run.verdict` and is withdrawn, its task stays `queued` (`docs/factory-events.md:256`, sentence below the verdict table); driver slot frees after the terminal event and confirmed child gone (daemon: list no longer shows name), module slot only on terminal event or `rt.started` |
| Argument bytes per run | fixed templates plus per-run arguments **65,536** bytes together; per-run cap per row = 65,536 minus fixed templates, also bounded by `args_bytes` max 64,976 (`docs/factory-events.md:456`); fixed templates at most 4,096 | request accepted | `proc.start_refused` (`reason = 5`, `bad_args`); also `arg_count > 256`, non-NUL-terminated or count mismatch |
| Output buffered per run before stored (`PROC_OUTPUT_BYTES_MAX`) | **1,048,576** bytes per stream (`BLOBS_BYTES_MAX`, `lib/drv/blobs/blobs.h:12`, `lib/drv/blobs/README.md:108`), 2 MiB per run for stdout and stderr | full stream buffer is flushed to `blobs_put` as one chunk | no growth: the pipe is left unread so the child blocks. A refused `blobs_put` has one behaviour: the driver does not emit `proc.output_stored` for that chunk, skips its index, sets that stream's `store_failed` bit in terminal `output_truncated`, and goes on reading; the refused chunk is lost and there is no stop of reading or retry loop (`docs/factory-events.md:82`, Decision 9). A held inlet still stops pipe reads |
| Output limits per stream (`output_limit_bytes`, `output_limit_chunks`); not yet enforced, see the follow-up | event values; `0` means the driver's default, as `docs/factory-events.md:450-451` says: default **4 GiB** per stream (`output_limit_bytes`) and **4,096** chunks per stream (`output_limit_chunks`) | chunk stored and emitted | stop storing that stream, set bit 0/1 of `output_truncated`, continue draining/discarding so the child completes |
| Helper children (`PROC_HELPERS_MAX`) | **4** at once, one per run slot | helper starts | a helper past the cap waits for a turn; its helper timeout still applies |

Chunks are at most 256 KiB (`PROCD_CHUNK_BYTES`, under `BLOBS_BYTES_MAX`), decided in #288 so that 16 run slots
keep 8 MiB of buffers; a full buffer is stored at once, and chunks are also stored after the flush interval below
and at exit, with one `proc.output_stored` per stored chunk. Each
stored chunk also makes `blobs_put` push an `io.blob_stored` through the blobs row whose `stored_kind` the driver
names (`lib/drv/blobs/README.md:59-64`, `lib/drv/blobs/blobs.h:105-109`), so each flush costs two events and two
fsyncs per stream.

The flush interval is a fixed 2,000 ms (`flush_ms`, set at init up to 60,000 ms), decided in #288: output that has
waited that long in a buffer is stored. A full 256 KiB buffer is still stored at once. Each flush costs two events
and two fsyncs per stream, and at 4 runs and one line a second that is at most 4 puts a second on the single loop
thread. The chunk-cap policy of draining rather than killing is also decided (`docs/factory-events.md:149-151`,
OQ 7 Option A): a noisy child still finishes and no `cap_policy` field is added.

The default of 4 concurrent runs replaces the earlier 32 and is **proposed, open for the maintainer** (owner run
count and memory budget): the events note records that 32 containers can need tens to hundreds of GB of RAM and
overcommit the host (`docs/factory-events.md:155`). The driver has 16 run
slots with a static 256 KiB buffer per stream, 8 MiB in all whatever the limit; the run limit (`run_limit`) starts
at 4 and is set at init up to 16 (#288; OQ 8 Option B as a future setting).

## 7. Packages

The target platform is Linux 5.9 or later: `pidfd_open` needs 5.3, `openat2` needs 5.6 and `close_range` needs
5.9; the driver refuses to start on an older kernel.

- **`lib/io/posix_proc` (#285):** the process port and its libc adapter, a const seam table shaped like
  `lib/io/posix_listen/posix_listen.h:159-171`: `fork` (or the `clone` form that shares memory until exec) then
  `execve` with fixed argv/env and no shell, not `posix_spawn` because it cannot set `PR_SET_PDEATHSIG`; the
  driver opens the `cwd` directory (`openat2` with `RESOLVE_BENEATH`) and passes the descriptor to the port; in
  the child before `execve`, reset signal mask and handlers, set `PR_SET_PDEATHSIG`, then check the parent id
  (`getppid()`) and exit if the parent is already gone; stdin from `/dev/null`, stdout/stderr on non-blocking
  pipes opened `pipe2(O_CLOEXEC)`, every other descriptor closed (`close_range` or closefrom), `setpgid` called
  in both the parent and the child, `fchdir` to the `cwd` descriptor; close-on-exec error pipe so a failed
  `exec` is reported before any start; rlimits for address space and CPU time from the request when set, process
  count from the row, plus `RLIMIT_CORE = 0`; environment only from the row's fixed `name=value` pairs plus the
  tag; tags are read from `/proc/<pid>/environ`, which only the same user can read; exit read without blocking
  via `pidfd` else `waitpid(WNOHANG)` with no zombie, and `wait4` for rusage; group `SIGTERM` then `SIGKILL`
  after a grace, signalling the group before reaping the leader (`WNOWAIT`); tag-aware named-child list/stop/watch
  scan hooks capped at `PROC_SCAN_MAX` 64 distinct runs (process groups, not processes) and process-group signal
  for #291, plus spawning the daemon row's helper commands through the same port; one non-blocking attempt per
  call; caller storage, no allocation; the stack of the memory-sharing `clone` is caller storage. `clubd` does
  not link it (#285).
- **`lib/drv/proc` (#287):** the driver package, kept under the gate's 1,000-line driver cap
  (`lib/drv/root/README.md:31-38`): app-declared program table with ordered argument templates and typed slots
  (identifier, unsigned integer, path; no text slot) and fixed `name=value` environment rows, credential option,
  argument/limit validation, `again` answers, at-limit and other `start_refused` answers, wait-set use from #266,
  output buffering through `blobs_put` with one refusal policy (hold the buffer, stop that pipe's reads, retry),
  wall-time kill and `proc.timed_out`, kill ladder, daemon helper rows (stop/list with own cap, timeout and failure
  answer) and slot freeing only after the list shows the container gone, start-up sweep of orphaned children, and
  `idle_ms = UINT32_MAX` with no runs. The app wires it through root's declared driver table (`root_driver_spec`,
  `lib/drv/root/README.md:9-17`) with a `start` hook for the scan. Estimated size: about 890 lines across
  rows/validation (~150), request/again (~100), child table/spawn (~120), output/blobs/refusal policy (~180),
  waits/timers/kill ladder (~180), start-up sweep (~100), registration (~60): 150 + 100 + 120 + 180 + 180 + 100 +
  60 = 890, leaving headroom under 1,000. It is generic library code: no factory types or strings (`AGENTS.md:11-12`,
  `docs/architecture.md:747-749`).
- **`lib/sim/simproc` (#286):** the deterministic seam implementation and scripted programs/faults for #285, as
  described in §5, including daemon helper failures and a stable instance key across simulated restarts; extends
  `hostsim` with process-driver crash points.
- **Run table and deadlines:** they live in the **factory's own pure run module (#290)**, not in a new
  `lib/mod/proc`. The factory owns `run_id -> {task_id, purpose}`, `run.lost` and `run.verdict`
  (`docs/factory-events.md:35-39`, `docs/factory-events.md:72`), and a generic library module may hold neither
  system fields nor factory strings (`AGENTS.md:11-12`); the driver keeps only its transient process table (fds,
  buffers, local timers). Deadlines in that pure module use `lib/mod/clock` ticks (§5). No package is created for
  this note.

## 8. Vocabulary

This note uses `docs/factory-events.md`'s names, ownership and fields unchanged (issue #276): the nine `proc`
entries of Decision 2, no PID, `run_id` as identity, `starts` and `request_seq`, `corr_id` replacing `task_id`,
`_wanted` requests, separate `proc.unknown`, `proc.start_refused`, `proc.output_stored` by reference and
`blobs_put` refusal bits, and the `again` rule of Decision 7 (`docs/factory-events.md:210-247`). The generic word
`untrusted` replaces "agent flag". Decisions settled here with their reasons:

- **Wall-time enforcement by the driver (OQ 4 Option A, §5):** the driver enforces `wall_limit_ms` locally and
  emits `proc.timed_out`, while the pure module keeps a tick deadline for recovery, because process isolation
  needs a safety net even if the host stalls and the issue asks for `timed out` (`docs/factory-events.md:136-139`);
  `proc.killed` with `reason = 2` (`timeout_policy`) counts as timeout in the verdict rules (change (c)).
- **Chunk-cap policy (OQ 7 Option A, §6):** stop storing at the chunk cap, set bit 0/1 of `output_truncated`, and
  drain, because the child can finish and no new event field is needed (`docs/factory-events.md:149-151`).
- **Provisional `proc.start_refused` (OQ 9 Option A, §1, §2, §6):** keep the entry for known not-started
  refusals, because `proc.unknown` must mean the child may have run (`docs/factory-events.md:159-162`), with
  `reason = 1` (`at_limit`) withdrawing the run and keeping the task `queued` (changes (d), (f), (g)).
- **256 KiB chunks and a 2,000 ms flush (#288, §6):** chunks up to 256 KiB so that 16 slots keep 8 MiB of
  buffers; output is stored when a buffer is full, after 2,000 ms, and at exit.
- **Clean host stop (§5):** run the `SIGTERM`/`SIGKILL` ladder before exit, because runs end as `run.lost`
  either way and only the timing differs.
- **Refused `blobs_put` (Decision 9, replaced by #288):** hold the full buffer and stop reading that pipe until a put
  succeeds, so the child blocks and no output is lost; the wall limit still ends the run (#288).

The defaults still **proposed, open for the maintainer** are listed under "Questions only the maintainer can
answer" below.

## Changes this note makes to the events note

Made in this note's hops (paths and line numbers are those of `docs/factory-events.md`):

- **(a) Argument encoding, `docs/factory-events.md:456` (changed in hop 2):** the `args_bytes` row now says
  NUL-terminated instead of NUL-separated. "Separated" cannot tell zero arguments from one empty argument (both
  have `args_bytes = 0`); NUL-terminated makes the count and byte length unambiguous.
- **(b) `cwd`, `docs/factory-events.md:454` (no change):** `cwd` stays a work-tree handle in events; the driver
  resolves it to a directory under its declared work root and confines it there (§3), so the event's text needs no
  change.
- **(c) `proc.killed` reason 2 counts as timeout, `docs/factory-events.md:255` (changed in hop 2):** verdict rule 1
  now also takes `proc.killed` with `reason == 2` (`timeout_policy`), because a kill under timeout policy is a
  timeout in the verdict rules.
- **(d) `at_limit` requeues, `docs/factory-events.md:256` (changed in hop 2):** verdict rule 2 now excludes
  `proc.start_refused` with `reason == 1` (`at_limit`) from `crashed` and says the task is requeued, because a
  start refused at the run limit has not crashed and must wait for a slot.
- **(e) D1 (disagreement, settled): concurrent runs, `docs/factory-events.md:153-154`, `:156` and `:274`
  (changed in hop 3):** the events note's figure 32 is now 4 in open question 8 and its Capacities row, including
  "4th run", matching this note's 4 (§6); the overcommit sentence at `:155` is unchanged, and 4 stays proposed,
  open for the maintainer (owner run count and memory budget).
- **(f) E1, `at_limit` verdict, sentence directly below the verdict table after `docs/factory-events.md:263`
  (added in hop 3):** a start refused at the run limit (`proc.start_refused` with `reason = 1`, `at_limit`) gets
  no `run.verdict`; the run is withdrawn and its task stays `queued`. No verdict code and no table row is added.
- **(g) E2, `result.review_recorded.outcome`, `docs/factory-events.md:708` (changed in hop 3):** the
  `outcome = 2` description no longer counts a review run refused at the run limit as failed; such a review run
  is requeued.
- **(i) Check run refused at `at_limit`, `docs/factory-events.md:290` (changed in hop 4):** the
  `result.checks_asked` effect mapping row now says a check run whose start is refused at the run limit
  (`proc.start_refused` with `reason == 1`, `at_limit`) is requeued, not closed as `overall = 3 error`, matching
  the review outcome row at `:708`, because a check refused at the limit has not run.

Changes and disagreements recorded but not made in this hop:

- **(h) Task file fields:** no event field is needed for the task file, because the factory's module that
  prepares the work tree writes it before the start; who creates the work tree stays open in
  `docs/factory-events.md:201` (OQ 17), to be settled by #292 or the `scm` work-tree step.
- **(j) N5, `proc.unknown.request_kind` for an orphan container:** `docs/factory-events.md:566` defines
  `request_kind` as `head.kind` of the unanswered request, which does not cover a container found at the
  start-up sweep: its name carries no kind and the tag is not on the container, so this note proposes
  `request_kind = 0` and states the list output is one name per line matched by the instance-key prefix (§4). The
  events note row is not changed in this hop.
- **(k) D2 (disagreement, settled): caps of `0`:** both notes say `0` means the driver's default
  (`docs/factory-events.md:450-451`). This note states each default in §6 (4 GiB per stream and 4,096 chunks
  per stream); for an `untrusted` row, `cpu_limit_ms = 0` and `mem_limit_bytes = 0` never mean no limit: the row
  carries its own default as fixed configuration, `0` selects that default, and the start check refuses an
  `untrusted` row without one. The events note is not changed for D2.

## Questions only the maintainer can answer

Only what needs the owner; every item marked proposed in this note appears here with its proposal in one line:

1. **Run count and the factory host's memory budget:** proposal: start at 4 runs at once (8 MiB output buffers),
   tunable at init; 32 runs would reach 64 MiB of buffers, 128 runs 256 MiB and 256 runs 512 MiB before container
   memory, and 32 containers can need tens to hundreds of GB of RAM.
2. **Control group versus environment tag:** proposal: a control group where available, the environment tag
   otherwise; a cgroup needs a delegated directory on the host.
3. **Separate host user for agent runs:** proposal: run untrusted agent runs under a separate host user or always
   in a container, because same-user processes can read the credential file and a container process's
   environment.
4. **Output retention per run (up to 8 GiB per run, with no blob removal):** proposal: keep all blobs
   indefinitely as the blob driver does today, until a retention rule is defined outside the event model once no
   stored record needs the hash.
5. **Refusing to start when an orphan will not die or the start-up list fails:** proposal: refuse the start in
   both cases: name the surviving run and process on the operator line because a survivor can break the
   concurrent-run cap, and refuse when a start-up list fails (for example the runtime daemon is down) because
   presence is unknown; the alternative is to start with that slot marked busy.
6. **The two graces:** proposal: direct-child grace 5,000 ms (time a well-behaved child gets to flush and exit
   after the first signal) and drain grace 1,000 ms (bounded time to drain already-written pipe bytes before the
   terminal event, so a grandchild holding a pipe open does not delay it).

## Code changes

- **#285 (`lib/io/posix_proc`):** add the port header, seam table and libc adapter for `fork`/`clone`+`execve`
  (not `posix_spawn`), fixed argv and fixed row environment, reset signal mask/handlers in the child,
  `PR_SET_PDEATHSIG` then parent-id check before `execve`, `close_range`/closefrom, `/dev/null` stdin, non-blocking
  `pipe2(O_CLOEXEC)` stdout/stderr pipes, close-on-exec error pipe for failed `exec`, process group, `fchdir` to
  the cwd handle, rlimits (`RLIMIT_AS` and `RLIMIT_CPU` from the request when set, `RLIMIT_NPROC` from the row,
  `RLIMIT_CORE = 0`), `pidfd`/`waitpid(WNOHANG)` exit without zombies, `wait4` rusage, group `SIGTERM` then
  `SIGKILL` with the group signalled before the leader is reaped, named-child list/stop/watch scan hooks capped at
  `PROC_SCAN_MAX` 64 distinct runs (groups, not processes), helper-child spawn through the same port for daemon
  rows, and tag hooks for #291; scripted and real tests; `clubd` links none of it.
- **#286 (`lib/sim/simproc`, `lib/sim/hostsim`):** implement the #285 seam with scripted programs, timed output,
  exit/hang, start/pipe/signal faults plus grandchild-holding-pipe, ignore-SIGTERM, survive-SIGKILL, recycled-PID,
  held-inlet, daemon list/stop failure or hang and client-dies-while-container-runs faults, a stable instance key
  across simulated restarts, seeded deterministic calls/times and surviving named children; add `hostsim`
  crash-point coverage at every write point of the process seam.
- **#287 (`lib/drv/proc`):** add the driver with app-declared program rows of ordered argument templates and typed
  slots (identifier, unsigned integer, path; no text slot), fixed `name=value` environment rows, credential option,
  argument/limit and cwd confinement checks, request storing/`again` answers, known-not-started refusals, output
  through `blobs_put` whose refusal holds the buffer and stops that pipe's reads until a put succeeds, a blobs row
  naming its `stored_kind`, wall-limit timeout, #266 wait integration, idle-with-no-runs behaviour, held-inlet
  behaviour, daemon helper stop/list rows with their own cap, timeouts and failure answers, slot freeing only
  after the list no longer shows the container, start-up orphan sweep counting runs, clean-exit kill ladder, and
  tests, under the 1,000-line cap.
- **#288 (output in `lib/drv/proc`):** implement 256 KiB chunks, immediate full-buffer store, a 2,000 ms flush
  and exit store, one `proc.output_stored` plus one `io.blob_stored` per stored chunk, a refused `blobs_put`
  holding the buffer and stopping that pipe's reads until a put succeeds, and tests; per-stream output
  limits are not yet enforced, see the follow-up.
- **#290 (factory's own pure run module):** implement the run table and `run_id -> {task_id, purpose}` mapping,
  defaults for `0` caps stated as 4 GiB and 4,096 chunks per stream, tick-counted deadlines in `lib/mod/clock`,
  `rt.started` unknown/no-restart recovery, `run.lost`, slot freeing only on terminal `proc` event or at
  `rt.started`, `run.verdict` with `proc.killed` reason 2 as timeout, no `run.verdict` and requeue for `at_limit`
  (review and check runs requeued too), count capped at 4, with restart and tick tests.
- **#291 (restart cleanup):** add the child environment tag and the stable per-app instance key in the app's state
  directory, the startup scan by run capped at 64 distinct runs, stopping old children with the declared list/stop
  rows or group `SIGTERM`/`SIGKILL` before the loop with one pending `proc.unknown` (`reason = 2`,
  `request_seq = 0`, `request_kind` from the direct tag or `0` for a container, list output one name per line
  matched by the instance-key prefix) per old run, bounded watching rather than reaping, the failed-stop refusal
  decision, and crash/restart tests over `simproc`.

## As built: restart cleanup (#291)

- **Tag.** A keyed driver (`procd_config.instance`, 1 to 32 letters or digits) puts
  `SIMPLE_PROC_TAG=<instance>:<start kind>:<run_id>` first in every child's environment. The app keeps the
  instance in its state directory; creating that key file comes with the factory app's wiring (#294).
- **Scan.** A separate port, `pproc_scan_fn`, not a 25th member of `pproc_sys_t`. `pproc_scan_libc` walks `/proc`
  with `getdents64`, reads each `environ` in small pieces until the tagged entry ends, and groups matches by
  process group, skipping its own group; `simproc_scan` is the simulated one.
- **Sweep.** It runs on the driver's first turns rather than before the loop, but no child starts until it is
  done, so no new child runs next to an old one. Each group found gets `SIGTERM`, then `SIGKILL` every turn after
  the 5 s kill grace, and is watched for 5 s more. One `proc.unknown {run_id, request_seq 0, request_kind from the
  tag, reason 2}` per old run. A failed scan, more than 64 groups, or a group that outlives `SIGKILL` fails the
  sweep, and every start is then refused `at_limit` until the next restart (owner question 5, "refuse the start").
- **Run module.** At `rt.started` every open run, requested or started, becomes unknown through `run.lost`
  (restarted), so no run is started twice; the driver's later lost-child report changes nothing.
- **Containers.** A container is not a child and carries no tag; the docker client is a tagged child and is swept
  like any other. At `rt.started`, `run.container` asks for a `docker kill` helper for every container run that
  was open.
- **Simulation.** `simproc` programs may leave an orphan group (`leaves_orphan`) or one no signal ends
  (`orphan_stuck`); the driver kit crashes at every write point and checks no second start, no surviving orphan
  and one report per started run. The real test kills a forked host and shows the scan finds and ends the one
  surviving group.
