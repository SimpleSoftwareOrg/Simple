# posix_unix

Non-blocking Unix-domain stream socket listener (`AF_UNIX`, `SOCK_STREAM`) over a const OS seam table, with caller-owned connection slot storage.

## Why a separate package

`lib/io/posix_listen` binds loopback TCP (`127.0.0.1`) only, its seam table encodes IPv4 address/port operations (`reuse_addr`, `bind(ip, port)`, `getsockname`), and its connection count is a fixed macro (`PLIS_MAX_CONN = 4`). Modifying `lib/io/posix_listen` would also change an existing package linked by `clubd` through `lib/drv/socket`. Keeping `posix_unix` as a separate package gives `AF_UNIX` listeners their own seam (path, mode, `lstat`, `connect`, private-directory `mkdir`, `chmod`, `rename`, `unlink`, `rmdir`), caller-sized connection tables, and leaves `clubd` untouched.

## Mode without a window

`punix_listen` never relies on process-wide `umask`. It creates a private staging directory (`0700`, named `/.xx` with two base-36 characters giving 1,296 names) beside the target path, binds and `chmod`s the socket there (`/.xx/s`), calls `listen`, and publishes the socket onto the target path without replacing (`link` + `unlink` in libc). The socket never exists at its final path with a wider mode than requested.

## Path limits

Paths must be absolute, non-empty, without a trailing `/`, and at most `PUNIX_PATH_MAX` (107) bytes. Because the staging directory must live in the same parent directory so `rename(2)` and `link(2)` stay on the same filesystem, `parent_len(path) + PUNIX_STAGE_EXTRA` (6 bytes, for `/.xx/s` and `/.xx/o`) must also be at most 107 bytes. Valid `sun_path` paths whose parent directory is 102–105 bytes long (filename shorter than 5 bytes) are therefore refused with `PUNIX_ARG` before any OS call. Modes outside `0777` are also refused with `PUNIX_ARG`.

## Replacing an existing path

Before creating the staging directory, `punix_listen` pre-checks the target path with `lstat_kind` (avoiding any transient absence in the common case):

- Non-socket file (`PUNIX_KIND_OTHER`): refused with `PUNIX_NOTSOCK`; never moved or removed.
- Existing socket (`PUNIX_KIND_SOCK`): probed with `connect`. If `connect` succeeds (or returns `-EAGAIN` / `-EINPROGRESS` on a full backlog), another listener is alive and `punix_listen` returns `PUNIX_INUSE` without moving or removing it.
- Only when the pre-check sees a socket whose `connect` fails with `-ECONNREFUSED` does `punix_listen` proceed to replace it.

`punix_listen` never calls `unlink` on the public path. Instead, it creates the private `0700` stage directory and atomically moves the entry into it with `rename(path, stage/o)` (only one concurrent listener acquires the file; a loser gets `-ENOENT` and proceeds to bind and publish without replace). Inside the private stage directory, it re-checks with `lstat_kind` and `connect(stage/o)`:

- Non-socket file or live socket (or any `connect` error other than `-ECONNREFUSED`): restored with link-without-replace (`rename(stage/o, path)`), returning `PUNIX_NOTSOCK`, `PUNIX_INUSE`, or `PUNIX_NET`. If restoring fails (for example because the path was taken meanwhile), the file is left untouched in the private stage directory (never deleted) and `PUNIX_NET` is returned. If a losing process briefly moves a live socket aside after a pre-check race, clients connecting during that window get `ENOENT` and retry.
- Stale socket (`connect` failed with `-ECONNREFUSED` inside the stage directory): unlinked at `stage/o`, after which the new socket is bound, `chmod`ed, listened on, and published without replacing (`-EEXIST` cleans up the stage and re-checks `lstat_kind` to return `PUNIX_INUSE` or `PUNIX_NOTSOCK`).

Assumption: this protects against concurrent listeners and unprivileged file swaps in the parent directory. A process with the caller's UID (or root) can still access the `0700` stage directory directly.
