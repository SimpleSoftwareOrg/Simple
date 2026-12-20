# consolelock: the console lock probe driver

`lib/drv/consolelock` is a generic `drv` of `lib/drv/loop` that probes a lock file without blocking, following symlinks, or reading file contents.
It uses caller-provided static storage only and allocates nothing.

| File | Concern |
|---|---|
| `consolelock.h` | public types, `consolelock_stat_port`, `consolelock_posix_stat_port`, init, driver, classify, accessors |
| `src/consolelock.c` | config validation, fail-closed classification, change-only emission, `drv_inlet` push and 8-entry pending ring |
| `src/consolelock_posix.c` | real `consolelock_stat_port` backed by `posix_fs_lstat` in `lib/io/posix_fs` |

## Behaviour

- The OS probe arrives through the injected `consolelock_stat_port` (matching the injected-port shape of `lib/drv/socket`, `lib/drv/blobs`, and
  `lib/drv/clock`). `consolelock_posix_stat_port()` returns the real adapter, which calls `posix_fs_lstat` in `lib/io/posix_fs`.
  `posix_fs_lstat` uses `lstat` with a bounded `EINTR` retry loop (at most 16 attempts) without following a trailing symlink, opening, or reading the file.
  Parent directory components must be trusted as set out in `docs/posting/desk.md`.

- Before the first probe, `consolelock_is_locked` returns `true` (fail closed).
- On each `consolelock.probe` delivery (not marked `again`), the driver probes `lock_path` and classifies the result:
  - `CONSOLELOCK_STAT_MISSING` (`ENOENT`): `consolelock.unlocked`.
  - `CONSOLELOCK_STAT_REGULAR` owned by `expected_uid`: `consolelock.locked` with `CONSOLELOCK_REASON_HELD` (1).
  - `CONSOLELOCK_STAT_PERM` (`EACCES`, `EPERM`): `locked` with `CONSOLELOCK_REASON_PERM` (2).
  - `CONSOLELOCK_STAT_SYMLINK` (`S_ISLNK`, `ELOOP`): `locked` with `CONSOLELOCK_REASON_SYMLINK` (3).
  - `CONSOLELOCK_STAT_NOT_REGULAR` (not regular and not symlink): `locked` with `CONSOLELOCK_REASON_NOT_REGULAR` (4).
  - `CONSOLELOCK_STAT_REGULAR` with wrong owner: `locked` with `CONSOLELOCK_REASON_WRONG_OWNER` (5).
  - `CONSOLELOCK_STAT_IO`, any other error, unknown status, or malformed request: `locked` with `CONSOLELOCK_REASON_IO` (6).
- The driver emits once on the first probe, and afterwards only when the `(locked, reason)` pair changes.
- A symlink error, permission error, non-regular file, wrong owner, or I/O error never produces `unlocked`.
- `pending` holds up to 8 queued answers behind `drv_inlet`; excess answers increment `dropped_answers` (saturating).

## Limits

- `lock_path`: 1..255 bytes (`CONSOLELOCK_PATH_MAX`), no embedded NUL.
- `consolelock_pending`: 8 entries behind `drv_inlet`.
- `sizeof(consolelock)` is under 1 KiB of caller static storage.

## Desk binding map (for the later application)

`lib/drv/consolelock` has no dependency on `systems/`. The future `apps/desk` composition root binds:

| `consolelock` entry | `systems/desk/guest` entry | Note |
|---|---|---|
| `consolelock.probe` | periodic tick request | Emitted on each probe tick |
| `consolelock.locked` | `guest.console_probed` (`HELD` or `UNKNOWN`) | `HELD` (1) maps to `GUEST_CONSOLE_PROBE_HELD`; errors `2..6` map to `UNKNOWN` (3) |
| `consolelock.unlocked` | `guest.console_probed` (`FREE`) | Maps to `GUEST_CONSOLE_PROBE_FREE` (2) |

## Tests

- `consolelock_test`: start locked/unlocked, change-only emission, reason-change emission, every fail-closed error through `lib/sim/simfs`
  (including `SIMFS_FAULT_DIE` for I/O error and zero-byte size probe confirming content is never read), `again` ignored, init refusals,
  unknown status code fails closed.
- `consolelock_posix_test`: tests `consolelock_posix_stat_port` for NULL/empty path, missing path, and directory (locks with reason `4`).
  The full real-directory matrix (regular file, symlink, dangling symlink, directory, FIFO, `ENOTDIR`, and permission error) runs in
  `//lib/io/posix_fs:posix_fs_lstat_real_test`, which enters a temporary directory and uses relative names.
- `consolelock_fuzz`: feeds arbitrary stat outcomes, uids, and probes through the driver; checks first-probe emit, fail-closed invariant,
  closed reasons `1..6`, and no duplicate emits for unchanged `(locked, reason)`.
