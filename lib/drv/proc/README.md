# lib/drv/proc: runs as effects

The process driver of `docs/process-driver.md` (#287). A module asks for a run with `proc.start_wanted` and for
its end with `proc.kill_wanted`; the driver answers with `proc.started`, `proc.exited`, `proc.killed`,
`proc.timed_out`, `proc.unknown` and `proc.start_refused` (catalog `lib/mod/proc/catalog`). Children start through
`lib/io/posix_proc`; tests use `lib/sim/simproc`. `clubd` does not link this package.

## Declared programs

The app passes a table of rows (`procd_program`): a name, an absolute path, argument templates and fixed
`name=value` environment pairs, a process-count limit and, for an `untrusted` row, default CPU and memory limits
used when the request asks for 0. A template is fixed text around at most one typed slot: an identifier, an
unsigned integer, or a path below the work root. A slot is filled from the request's `args` (one NUL-terminated
value per slot, in order) or from the run id. A request that names no row, or whose values do not fit the slots
exactly, is refused; nothing else can be started. There is no shell and no free argument.

## Guarantees

- A request delivered `again` is never performed: it is answered `proc.unknown` reason 1.
- At most `run_limit` runs at once (default 4, at most 16 slots); one more start is refused `at_limit`.
- The wall limit is enforced: SIGTERM to the process group, SIGKILL after the kill grace (5 s), then
  `proc.timed_out`. A kill request runs the same ladder with its own grace and ends in `proc.killed`.
- Every start is answered `started` or `start_refused`; every started run ends in exactly one of `exited`,
  `killed` or `timed_out`, unless its wait fails (`unknown` reason 3).
- The work directory is opened through the caller's `procd_dirs` port, which must resolve the handle beneath the
  work root.
- With no runs, no queued answer and nothing held, `idle_ms` is `UINT32_MAX`: the driver never wakes the loop.

## Output

Each run and stream has a 256 KiB buffer (16 slots × 2 × 256 KiB = 8 MiB, inside `procd`). Pipes are read into
it. The buffer is stored with `blobs_put` when it is full, when output has waited 2 s (`flush_ms`), and when the
run is over. Each stored chunk is one `proc.output_stored {run_id, index, length, stream, hash}`, emitted only
after the blob is durable. A crash can leave a blob that no event names, never an event that names a missing blob.
The blob driver also answers each put with an `io.blob_stored` (stream = `run_id`) into the kind given as
`kinds.blob_stored`, which must be the `stored_kind` of a blob row for the driver's system. While a put is refused,
the full buffer is kept and its pipe is not read, so the child blocks; the terminal event of an ended run waits
until its last chunks are stored. Terminal events carry `stdout_chunks` and `stderr_chunks`.

## Not yet

- Removing old output (#289) and reading it back (#293).
- No restart tag and no start-up sweep (#291), no container or daemon rows (#292), no credentials (`cred_ref`
  must be empty).
- Waiting: without `config.watches` the driver polls every `poll_ms` (50 ms) while a run lives. Set `watches`
  only when the loop has a wait port (#266); the driver then reports each run's pipes and pidfd.
