# posix_unix

Non-blocking Unix-domain stream socket listener (`AF_UNIX`, `SOCK_STREAM`) over a const OS seam table, with caller-owned connection slot storage. Every call is ONE non-blocking attempt: no deadline, no retry. The only exceptions are `punix_wait`, `punix_wait_some` and `punix_wait_conn`, which may block up to the timeout the caller gives them.

## Memory and level

Level L2. `sizeof(punix_t) <= 128` bytes of caller storage, plus caller-provided arrays of `count` connection slots (`fds[count]`) and `count + 1` wait descriptors (`wait_fds[count + 1]`). Never allocates, never uses a thread, no VLAs. One thread at a time per `punix_t`; two `punix_t` are independent.

## Why a separate package

`lib/io/posix_listen` binds loopback TCP (`127.0.0.1`) only, its seam table encodes IPv4 address/port operations (`reuse_addr`, `bind(ip, port)`, `getsockname`), and its connection count is a fixed macro (`PLIS_MAX_CONN = 4`). Modifying `lib/io/posix_listen` would also change an existing package linked by `clubd` through `lib/drv/socket`. Keeping `posix_unix` as a separate package gives `AF_UNIX` listeners their own seam (path, mode, `lstat`, `connect`, private-directory `mkdir`, `chmod`, `rename`, `unlink`, `rmdir`), caller-sized connection tables, and leaves `clubd` untouched.

## Mode without a window

`punix_listen` never relies on process-wide `umask`. It creates a private staging directory (`0700`, named `/.xx` with two base-36 characters giving 1,296 names) beside the target path, immediately calls `chmod(stage, 0700)` so a restrictive process `umask` cannot leave the staging directory inaccessible, binds and `chmod`s the socket there (`/.xx/s`) to `mode`, calls `listen(PUNIX_BACKLOG)`, publishes the socket onto the target path without replacing (`link` + `unlink` in libc, failing with `-EEXIST` if the target exists), and removes the staging directory.

Stage names are derived from a hash of the path, mode, slot count, a per-listener counter, and the attempt index. If a generated stage name equals the target's last path component, that candidate is skipped and the next attempt is tried. If `mkdir_priv` returns `-EEXIST` for a stage name, `punix_listen` calls `rmdir` on that name once through the seam. Because `rmdir` succeeds only on an empty directory, an empty leftover from an earlier crash is removed and `mkdir_priv` is retried with that same name. If `rmdir` fails (for example because the directory is not empty, as when a restored file was preserved there), `punix_listen` leaves it untouched and goes on to the next stage name.

The socket never exists at its final path with a wider mode than requested.

## Path limits

Paths must be absolute (begin with `/`), non-empty, without a trailing `/`, and at most `PUNIX_PATH_MAX` (107) bytes (`sun_path` holds 108 bytes including the terminating NUL). Because the staging directory must live in the same parent directory so `rename(2)` and `link(2)` stay on the same filesystem, `parent_len(path) + PUNIX_STAGE_EXTRA` (6 bytes, for `/.xx/s` and `/.xx/o`) must also be at most 107 bytes. Valid `sun_path` paths whose parent directory is 102–105 bytes long (filename shorter than 5 bytes) are therefore refused with `PUNIX_ARG` before any OS call. Modes outside `0777` are also refused with `PUNIX_ARG`.

## Replacing an existing path

Before creating the staging directory, `punix_listen` pre-checks the target path with `lstat_kind` (avoiding any transient absence in the common case):

- Non-socket file (`PUNIX_KIND_OTHER`): refused with `PUNIX_NOTSOCK`; never moved or removed.
- Existing socket (`PUNIX_KIND_SOCK`): probed with `connect`. If `connect` succeeds (or returns `-EAGAIN` / `-EINPROGRESS` on a full backlog), another listener is alive and `PUNIX_INUSE` is returned without moving or removing it. If `connect` returns `-ENOENT`, the entry is gone: proceed directly to bind and publish without moving anything aside.
- `-ENOENT`: proceed directly to stage, bind, `chmod`, `listen`, and link-without-replace publish.

Only when the pre-check sees a socket whose `connect` fails with `-ECONNREFUSED` does `punix_listen` proceed to replace it.

`punix_listen` never calls `unlink` on the public path. Instead, it creates the private `0700` stage directory (followed by `chmod(stage, 0700)`) and atomically moves the entry into it with `rename_move(path, stage/o)` (only one concurrent listener acquires the file; a loser gets `-ENOENT` and proceeds to bind and publish without replace). Inside the private stage directory, it re-checks with `lstat_kind` and `connect(stage/o)`:

- If `lstat_kind(stage/o)` or `connect(stage/o)` returns `-ENOENT`, the entry is gone: proceed to bind and publish.
- Non-socket file or live socket (or any `connect` error other than `-ECONNREFUSED` and `-ENOENT`): restored by first trying the no-replace link (`rename(stage/o, path)`). If that fails (for example because the entry is a directory or another user's file), fall back to `lstat_kind(path)` and, only if that reports `-ENOENT`, call `rename_move(stage/o, path)`. There is a small race window in this fallback: between the `lstat_kind` and the `rename_move`, another entry may appear at the path and be replaced. If restoring fails (for example because the path is occupied), the file is left untouched in the private stage directory (never deleted) and `PUNIX_NET` is returned. Otherwise `rmdir(stage)` is called and `PUNIX_NOTSOCK`, `PUNIX_INUSE`, or `PUNIX_NET` is returned. If a losing process briefly moves a live socket aside after a pre-check race, clients connecting during that window get `ENOENT` and retry.
- Stale socket (`connect` failed with `-ECONNREFUSED` inside the stage directory): unlinked at `stage/o`, after which the new socket is bound, `chmod`ed, listened on, and published without replacing (`-EEXIST` cleans up the stage and re-checks `lstat_kind` to return `PUNIX_INUSE` or `PUNIX_NOTSOCK`).

Assumption: this protects against concurrent listeners and unprivileged file swaps in the parent directory. A process with the caller's UID (or root) can still access the `0700` stage directory directly.

## Seam (`punix_sys_t`)

`punix_sys_t` is a const table of seventeen functions; every one must be non-NULL. Every one returns `>= 0` or a negative errno value (`-EAGAIN`, `-EINTR`, ...). `ctx` is the `sys_ctx` given to init, unchanged (may be `NULL`). A file descriptor is an `int >= 0` (`0` is valid).

- `socket(ctx)`: a non-blocking, close-on-exec `AF_UNIX` `SOCK_STREAM` socket: fd or `-errno`.
- `bind(ctx, fd, path)`: `bind(2)` to `AF_UNIX` `path`. `0` or `-errno`.
- `listen(ctx, fd, backlog)`: `listen(2)`. `0` or `-errno`.
- `connect(ctx, fd, path)`: `connect(2)` to `AF_UNIX` `path`. `0` or `-errno`.
- `lstat_kind(ctx, path)`: `PUNIX_KIND_SOCK` if socket, `PUNIX_KIND_OTHER` if any other file type, `-ENOENT` if missing, or another `-errno`.
- `mkdir_priv(ctx, path)`: `mkdir(path, 0700)`. `0` or `-errno` (`-EEXIST` if it already exists).
- `chmod(ctx, path, mode)`: `chmod(path, mode)`. `0` or `-errno`.
- `rename(ctx, old_path, new_path)`: publish `old_path` at `new_path` without replacing `new_path` (`link` + `unlink`). `0`, `-EEXIST` if `new_path` exists, or another `-errno`.
- `rename_move(ctx, old_path, new_path)`: atomic `rename(2)` moving `old_path` to `new_path`. `0`, `-ENOENT` if `old_path` disappeared, or another `-errno`.
- `unlink(ctx, path)`: `unlink(path)`. `0` or `-errno`.
- `rmdir(ctx, path)`: `rmdir(path)`. `0` or `-errno`.
- `accept(ctx, fd)`: one non-blocking, close-on-exec accept; `-EAGAIN` when none waits; or `-errno`.
- `recv(ctx, fd, buf, cap)`: one recv of `cap >= 1` bytes: `1..cap`, `0` = EOS, or `-errno`.
- `send(ctx, fd, buf, len)`: one send of `len >= 1` bytes (`MSG_NOSIGNAL` in libc): `1..len` or `-errno`.
- `close(ctx, fd)`: closes `fd`; result ignored and never retried.
- `wait_readable(ctx, fds, count, timeout_ms)`: same contract as `plis_sys_t::wait_readable`.
- `wait_fd(ctx, fd, want_write, timeout_ms)`: same contract as `plis_sys_t::wait_fd`.

## API and result codes

- `punix_init(listener, sys, sys_ctx, slots)`: initialises caller storage for `slots.count` slots (`fds[count]`, `wait_fds[count + 1]`). Returns `false` and leaves `*listener` untouched when any pointer is `NULL`, any seam entry is `NULL`, `slots.count == 0`, or `slots.count > PUNIX_MAX_CONN`.
- `punix_init_real(listener, slots)`: calls `punix_init(listener, &punix_sys_libc, NULL, slots)`.
- `punix_is_listening(listener)`: true iff `listener` is non-NULL and listening.
- `punix_conn_open(listener, conn)`: true iff `listener` is non-NULL and slot `conn` holds an open connection.
- `punix_max_conn(listener)`: configured connection capacity (`0` when `listener` is `NULL`).
- `punix_listen(listener, path, mode)`: listen on absolute `path` with file permission `mode` (`0..0777`).
- `PUNIX_WATCH_LISTENER`: watch mask bit for the listener fd in `punix_wait_some`; slot `index` uses bit `index` (`0 <= index < PUNIX_MAX_CONN <= 63`).
- `PUNIX_OK`: done.
- `PUNIX_AGAIN`: nothing now (outputs untouched; try again later).
- `PUNIX_NET`: an OS call failed (any errno other than `-EAGAIN`/`-EINTR`), including failure to restore a moved-aside file (in which case it is preserved in the private stage directory); outputs untouched.
- `PUNIX_ARG`: invalid argument, bad path/mode, closed/out-of-range conn, or wrong listening state.
- `PUNIX_INUSE`: (listen only) another listener is alive on the path.
- `PUNIX_NOTSOCK`: (listen only) the path exists and is not a socket; it was not removed.

## Tests

The scripted suites test listening, staging, mode handling, stale-socket replacement, and connection operations through the `punix_sys_t` seam. The real-socket suite (`tests/real_test.c`) creates a private `0700` directory with `mkdtemp` using `TMPDIR` when it is set, absolute, and short enough for the directory, staging suffix, and socket name to fit in `sun_path`; otherwise (unset, relative, or too long), it falls back to `/tmp/pu.XXXXXX`. Every real-socket test unlinks its files and removes its temporary directory on completion.
