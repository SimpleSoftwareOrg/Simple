/* lib/io/posix_unix/posix_unix.h: a non-blocking Unix-domain stream socket listener (AF_UNIX) with a caller-sized
 * table of accepted connections held in caller storage. Every call is ONE non-blocking attempt: no deadline, no retry.
 * The only exceptions are punix_wait, punix_wait_some and punix_wait_conn, which may block up to the timeout the
 * caller gives them. Everything the OS does goes through a const seam table, so the whole module is testable with a
 * scripted seam.
 *
 * Level L2.
 * Memory: sizeof(punix_t) <= 128 bytes of caller storage, plus caller-provided arrays of `max_conn` connection slots
 * and `max_conn + 1` wait descriptors. Never allocates, never uses a thread, no VLAs. One thread at a time per
 * punix_t; two punix_t are independent.
 *
 * ---- Path and mode -------------------------------------------------------------------------------------
 * Paths must be absolute (begin with '/'), non-empty, without a trailing '/', and at most PUNIX_PATH_MAX (107)
 * bytes (sun_path holds 108 bytes including the terminating NUL). In addition, the parent directory length (0
 * when directly under '/') plus PUNIX_STAGE_EXTRA (6, for "/.xx/s" or "/.xx/o") must be at most PUNIX_PATH_MAX
 * (107) bytes, because the socket is staged and probed inside a private 0700 directory in the same parent
 * directory so rename(2) and link(2) remain on the same filesystem. Consequently, valid sun_path paths whose
 * parent directory is 102..105 bytes long (filename shorter than 5 bytes) are still refused with PUNIX_ARG.
 * Modes must fit in 0777. Invalid paths or modes are refused with PUNIX_ARG before any seam call.
 *
 * To avoid any window in which the socket file exists at its final path with a wider mode than requested (and
 * without touching process-wide umask), punix_listen creates a fresh private directory (mode 0700) beside the
 * target path, binds the socket inside it, chmods the socket to `mode`, calls listen(PUNIX_BACKLOG), publishes the
 * socket onto the final path without replacing any existing entry (failing with -EEXIST), and removes the staging
 * directory. Stage names use two base-36 characters (1,296 distinct names) derived from a hash of the path, mode,
 * slot count, a per-listener counter, and the attempt index. If a process crashes between mkdir_priv and rmdir
 * (or if restoring a moved file fails), a mode-0700 `.xx` directory is left in the parent directory;
 * punix_listen never deletes leftover stage directories.
 *
 * ---- Replacing an existing path ------------------------------------------------------------------------
 * Before creating the staging directory, lstat_kind pre-checks the target path (avoiding any transient absence in
 * the common case where a non-socket file or live socket already occupies the path):
 *   - non-socket file: refused with PUNIX_NOTSOCK, never moved or removed.
 *   - existing socket: a probe socket connects to it. If connect returns 0, -EAGAIN or -EINPROGRESS, another
 *     listener is alive and PUNIX_INUSE is returned without moving or removing it.
 *   - -ENOENT: proceed directly to stage, bind, chmod, listen, and link-without-replace publish.
 *
 * Only when the pre-check sees a socket whose connect fails with -ECONNREFUSED does punix_listen replace it.
 * To prevent concurrent listeners from unlinking each other's live sockets and to guarantee a swapped non-socket
 * file is never deleted, punix_listen NEVER calls unlink on the public path:
 *   1. It creates the private 0700 stage directory and calls rename_move(path, stage/o) (atomic rename(2): at
 *      most one process acquires the file; a loser sees -ENOENT and proceeds to bind and publish without replace).
 *   2. Inside the private stage directory (where no other unprivileged user can swap it), it calls lstat_kind and,
 *      if it is a socket, connect(stage/o).
 *   3. If the moved entry is not a socket, is a live socket (connect 0, -EAGAIN, -EINPROGRESS), or connect fails
 *      with an error other than -ECONNREFUSED, punix_listen restores it with rename(stage/o, path)
 *      (link-without-replace) and returns PUNIX_NOTSOCK, PUNIX_INUSE, or PUNIX_NET respectively. If restoring fails
 *      (for example because the path was taken meanwhile), the file is left untouched in the private stage
 *      directory (never deleted) and PUNIX_NET is returned. Note: if a losing process transiently moves a live
 *      socket aside after a pre-check race, clients connecting during that brief window receive ENOENT and retry.
 *   4. Only a socket inside the private stage directory whose connect fails with -ECONNREFUSED is unlinked (at
 *      stage/o).
 *   5. Finally, the new socket is published without replacing (rename(stage/s, path)); -EEXIST cleans up the
 *      stage and a fresh lstat_kind turns it into PUNIX_INUSE (socket) or PUNIX_NOTSOCK (non-socket).
 *
 * Assumption: this design protects against concurrent listeners and unprivileged file swaps in the parent
 * directory. A process with the caller's UID (or root) can still access the 0700 stage directory directly.
 *
 * ---- Seam ----------------------------------------------------------------------------------------------
 * `punix_sys_t` is a const table of seventeen functions; every one must be non-NULL. Every one returns >= 0 (as
 * said below) or a NEGATIVE errno value (-EAGAIN, -EINTR, ...). `ctx` is the sys_ctx given to init, unchanged
 * (may be NULL). A file descriptor is an int >= 0 (0 is valid).
 *   socket(ctx)                 a NON-BLOCKING, close-on-exec AF_UNIX SOCK_STREAM socket: fd or -errno.
 *   bind(ctx, fd, path)         bind(2) to AF_UNIX `path`. 0 or -errno.
 *   listen(ctx, fd, backlog)    listen(2). 0 or -errno.
 *   connect(ctx, fd, path)      connect(2) to AF_UNIX `path`. 0 or -errno.
 *   lstat_kind(ctx, path)       PUNIX_KIND_SOCK if socket, PUNIX_KIND_OTHER if any other file type, -ENOENT if
 *                               missing, or another -errno.
 *   mkdir_priv(ctx, path)       mkdir(path, 0700). 0 or -errno (-EEXIST if it already exists).
 *   chmod(ctx, path, mode)      chmod(path, mode). 0 or -errno.
 *   rename(ctx, oldp, newp)     publish oldp at newp WITHOUT replacing newp (renameat2 RENAME_NOREPLACE, or
 *                               link + unlink). 0, -EEXIST if newp exists, or another -errno.
 *   rename_move(ctx, oldp, newp) atomic rename(2) moving oldp to newp (used to move an existing path into the
 *                               fresh private stage directory). 0, -ENOENT if oldp disappeared, or another -errno.
 *   unlink(ctx, path)           unlink(path). 0 or -errno.
 *   rmdir(ctx, path)            rmdir(path). 0 or -errno.
 *   accept(ctx, fd)             one non-blocking, close-on-exec accept; -EAGAIN when none waits; or -errno.
 *   recv(ctx, fd, buf, cap)     one recv of cap >= 1 bytes: 1..cap, 0 = EOS, or -errno.
 *   send(ctx, fd, buf, len)     one send of len >= 1 bytes (MSG_NOSIGNAL in libc): 1..len or -errno.
 *   close(ctx, fd)              closes fd; result ignored and never retried.
 *   wait_readable(ctx, fds, n, timeout_ms)  same contract as plis_sys_t::wait_readable.
 *   wait_fd(ctx, fd, want_write, timeout_ms) same contract as plis_sys_t::wait_fd.
 *
 * ---- Result codes --------------------------------------------------------------------------------------
 *   PUNIX_OK       done.
 *   PUNIX_AGAIN    nothing now (outputs untouched; try again later).
 *   PUNIX_NET      an OS call failed (any errno other than the AGAIN ones below), including failure to restore
 *                  a moved-aside file (in which case it is preserved in the private stage directory); outputs
 *                  untouched.
 *   PUNIX_ARG      invalid argument, bad path/mode, closed/out-of-range conn, or wrong listening state.
 *   PUNIX_INUSE    (listen only) another listener is alive on the path.
 *   PUNIX_NOTSOCK  (listen only) the path exists and is not a socket; it was not removed.
 */
#ifndef POSIX_UNIX_POSIX_UNIX_H
#define POSIX_UNIX_POSIX_UNIX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PUNIX_PATH_MAX 107u    /* max bytes in sun_path excluding terminating NUL */
#define PUNIX_STAGE_EXTRA 6u   /* bytes of "/.xx/s" (or "/.xx/o") appended to the parent directory path */
#define PUNIX_MAX_CONN 31u     /* max accepted connection slots; max_conn + 1 fits in poll and 64-bit watch mask */
#define PUNIX_BACKLOG 4        /* backlog passed to the seam's listen */

enum {
    PUNIX_KIND_SOCK = 1,
    PUNIX_KIND_OTHER = 2
};

typedef struct punix_sys_t {
    int64_t (*socket)(void *ctx);
    int64_t (*bind)(void *ctx, int fd, const char *path);
    int64_t (*listen)(void *ctx, int fd, int backlog);
    int64_t (*connect)(void *ctx, int fd, const char *path);
    int64_t (*lstat_kind)(void *ctx, const char *path);
    int64_t (*mkdir_priv)(void *ctx, const char *path);
    int64_t (*chmod)(void *ctx, const char *path, uint32_t mode);
    int64_t (*rename)(void *ctx, const char *old_path, const char *new_path);
    int64_t (*rename_move)(void *ctx, const char *old_path, const char *new_path);
    int64_t (*unlink)(void *ctx, const char *path);
    int64_t (*rmdir)(void *ctx, const char *path);
    int64_t (*accept)(void *ctx, int fd);
    int64_t (*recv)(void *ctx, int fd, void *buf, size_t cap);
    int64_t (*send)(void *ctx, int fd, const void *buf, size_t len);
    int64_t (*close)(void *ctx, int fd);
    int64_t (*wait_readable)(void *ctx, const int *fds, size_t n, uint32_t timeout_ms);
    int64_t (*wait_fd)(void *ctx, int fd, bool want_write, uint32_t timeout_ms);
} punix_sys_t;

/* The real libc table. */
extern const punix_sys_t punix_sys_libc;

typedef enum {
    PUNIX_OK = 0,
    PUNIX_AGAIN,
    PUNIX_NET,
    PUNIX_ARG,
    PUNIX_INUSE,
    PUNIX_NOTSOCK
} punix_rc_t;

typedef enum {
    PUNIX_READABLE = 1,
    PUNIX_WRITABLE = 2
} punix_want_t;

/* Caller-provided storage (<= 128 bytes). Treat fields as opaque; use only the functions. */
typedef struct punix_t {
    const punix_sys_t *sys;
    void *sys_ctx;
    int32_t lfd;       /* listener fd, -1 when not listening */
    int32_t *fd;       /* caller-owned array of max_conn accepted fds, -1 = free */
    int *wait_fds;     /* caller-owned scratch array of max_conn + 1 ints */
    uint32_t max_conn;  /* connection slot count (1..PUNIX_MAX_CONN) */
    uint32_t stage_seq; /* per-listener counter mixed into staging directory names */
} punix_t;

/* Caller-provided connection slot storage. */
typedef struct punix_slots_t {
    int32_t *fds;
    int *wait_fds;
    uint32_t count;
} punix_slots_t;

typedef struct punix_buf_t {
    void *ptr;
    size_t len;
} punix_buf_t;

typedef struct punix_cbuf_t {
    const void *ptr;
    size_t len;
} punix_cbuf_t;

/* Initialise over `sys`/`sys_ctx` with caller storage for `slots.count` slots (`fds[count]`, `wait_fds[count + 1]`).
 * Returns false and leaves *p untouched when any pointer is NULL, any seam entry is NULL, `slots.count == 0`,
 * or `slots.count > PUNIX_MAX_CONN`. */
bool punix_init(punix_t *p, const punix_sys_t *sys, void *sys_ctx, punix_slots_t slots);

/* punix_init(p, &punix_sys_libc, NULL, slots). */
bool punix_init_real(punix_t *p, punix_slots_t slots);

/* True iff p is non-NULL and listening. */
bool punix_is_listening(const punix_t *p);

/* True iff p is non-NULL and slot `conn` holds an open connection. */
bool punix_conn_open(const punix_t *p, uint32_t conn);

/* Configured connection capacity (0 when p is NULL). */
uint32_t punix_max_conn(const punix_t *p);

/* Listen on absolute `path` with file permission `mode` (0..0777). */
punix_rc_t punix_listen(punix_t *p, const char *path, uint32_t mode);
punix_rc_t punix_accept(punix_t *p, uint32_t *conn);
punix_rc_t punix_recv(punix_t *p, uint32_t conn, punix_buf_t buf, size_t *n);
punix_rc_t punix_send(punix_t *p, uint32_t conn, punix_cbuf_t buf, size_t *n);
punix_rc_t punix_close_conn(punix_t *p, uint32_t conn);
punix_rc_t punix_wait(punix_t *p, uint32_t timeout_ms);

/* Watch mask bit for the listener fd in punix_wait_some; slot i uses bit i (0 <= i < PUNIX_MAX_CONN <= 63). */
#define PUNIX_WATCH_LISTENER ((uint64_t)1u << 63)

punix_rc_t punix_wait_some(punix_t *p, uint64_t watch, uint32_t timeout_ms);
punix_rc_t punix_wait_conn(punix_t *p, uint32_t conn, punix_want_t want, uint32_t timeout_ms);
punix_rc_t punix_close(punix_t *p);

#endif
