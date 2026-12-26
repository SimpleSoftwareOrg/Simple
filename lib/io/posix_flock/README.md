# lib/io/posix_flock

The lock port (`ports_lock_t` of `lib/base/ports`) over `flock`, for programs that must run only once on a folder. The kernel frees the lock
when the program dies, however it dies.

    static pflock lock;
    pflock_init_real(&lock);
    ports_lock_t port = pflock_port(&lock);
    port.ops->acquire(port.ctx, path, deadline_ms);

- The key is the path of the lock file, at most 1023 bytes. A missing file is made with mode 0600. A missing folder is `PORTS_LOCK_E_ERROR`.
- This module never deletes the file, and nobody else should while programs use it: a new file of the same name is another lock.
- `deadline_ms` is a time of `CLOCK_MONOTONIC` in milliseconds, as `posix_clock` gives it. A passed one is exactly one attempt; else it tries
  every 10 ms and once more at the deadline. `PORTS_NO_DEADLINE` tries for ever.
- The descriptor is close-on-exec: a started program does not keep the lock. A `fork` without `exec` shares the lock; a release in either
  process frees it for both.
- `pflock_sys` is the table of the five calls to the system; tests give their own. Caller storage only; one thread at a time per object.
