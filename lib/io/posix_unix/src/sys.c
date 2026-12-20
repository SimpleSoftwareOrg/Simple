/* The real libc seam over POSIX AF_UNIX sockets (see posix_unix.h). Ignores ctx. */
#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

#include "lib/io/posix_unix/posix_unix.h"

static int64_t neg_errno(void) {
    return -(int64_t)errno;
}

static int64_t fill_sun(struct sockaddr_un *sa, const char *path) {
    if (path == NULL) {
        return -(int64_t)EINVAL;
    }
    size_t n = strlen(path);
    if (n == 0u || n > PUNIX_PATH_MAX || n >= sizeof(sa->sun_path)) {
        return -(int64_t)ENAMETOOLONG;
    }
    memset(sa, 0, sizeof *sa);
    sa->sun_family = AF_UNIX;
    memcpy(sa->sun_path, path, n + 1u);
    return 0;
}

static int64_t s_socket(void *ctx) {
    (void)ctx;
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    return fd < 0 ? neg_errno() : (int64_t)fd;
}

static int64_t s_bind(void *ctx, int fd, const char *path) {
    (void)ctx;
    struct sockaddr_un sa;
    int64_t err = fill_sun(&sa, path);
    if (err < 0) {
        return err;
    }
    _Static_assert(sizeof(struct sockaddr_un) == 110u, "sockaddr_un size");
    return bind(fd, &sa, 110u) == 0 ? 0 : neg_errno();
}

static int64_t s_listen(void *ctx, int fd, int backlog) {
    (void)ctx;
    return listen(fd, backlog) == 0 ? 0 : neg_errno();
}

static int64_t s_connect(void *ctx, int fd, const char *path) {
    (void)ctx;
    struct sockaddr_un sa;
    int64_t err = fill_sun(&sa, path);
    if (err < 0) {
        return err;
    }
    return connect(fd, &sa, 110u) == 0 ? 0 : neg_errno();
}

static int64_t s_lstat_kind(void *ctx, const char *path) {
    (void)ctx;
    struct stat st;
    if (lstat(path, &st) != 0) {
        return neg_errno();
    }
    return S_ISSOCK(st.st_mode) ? PUNIX_KIND_SOCK : PUNIX_KIND_OTHER;
}

static int64_t s_mkdir_priv(void *ctx, const char *path) {
    (void)ctx;
    return mkdir(path, 0700) == 0 ? 0 : neg_errno();
}

static int64_t s_chmod(void *ctx, const char *path, uint32_t mode) {
    (void)ctx;
    return chmod(path, (mode_t)mode) == 0 ? 0 : neg_errno();
}

static int64_t s_rename(void *ctx, const char *old_path, const char *new_path) {
    (void)ctx;
    if (link(old_path, new_path) != 0) {
        return neg_errno();
    }
    (void)unlink(old_path);
    return 0;
}

static int64_t s_rename_move(void *ctx, const char *old_path, const char *new_path) {
    (void)ctx;
    return rename(old_path, new_path) == 0 ? 0 : neg_errno();
}

static int64_t s_unlink(void *ctx, const char *path) {
    (void)ctx;
    return unlink(path) == 0 ? 0 : neg_errno();
}

static int64_t s_rmdir(void *ctx, const char *path) {
    (void)ctx;
    return rmdir(path) == 0 ? 0 : neg_errno();
}

static int64_t s_accept(void *ctx, int fd) {
    (void)ctx;
    int c = accept4(fd, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
    return c < 0 ? neg_errno() : (int64_t)c;
}

static int64_t s_recv(void *ctx, int fd, void *buf, size_t cap) {
    (void)ctx;
    ssize_t n = recv(fd, buf, cap, 0);
    return n < 0 ? neg_errno() : (int64_t)n;
}

static int64_t s_send(void *ctx, int fd, const void *buf, size_t len) {
    (void)ctx;
    ssize_t n = send(fd, buf, len, MSG_NOSIGNAL);
    return n < 0 ? neg_errno() : (int64_t)n;
}

static int64_t s_close(void *ctx, int fd) {
    (void)ctx;
    return close(fd) == 0 ? 0 : neg_errno();
}

static int64_t check_nval(const struct pollfd *pf, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if ((pf[i].revents & POLLNVAL) != 0) {
            return -(int64_t)EBADF;
        }
    }
    return 0;
}

static int64_t s_wait(void *ctx, const int *fds, size_t n, uint32_t timeout_ms) {
    (void)ctx;
    struct pollfd pf[PUNIX_MAX_CONN + 1u];
    if ((fds == NULL && n != 0u) || n > PUNIX_MAX_CONN + 1u) {
        return -(int64_t)EINVAL;
    }
    for (size_t i = 0; i < n; i++) {
        pf[i] = (struct pollfd){fds[i], POLLIN, 0};
    }
    int ms = timeout_ms > (uint32_t)INT_MAX ? INT_MAX : (int)timeout_ms;
    int r = poll(pf, (nfds_t)n, ms);
    if (r < 0) {
        return neg_errno();
    }
    int64_t bad = check_nval(pf, n);
    return bad < 0 ? bad : (int64_t)r;
}

static int64_t s_wait_fd(void *ctx, int fd, bool want_write, uint32_t timeout_ms) {
    (void)ctx;
    struct pollfd pf = {fd, want_write ? POLLOUT : POLLIN, 0};
    int ms = timeout_ms > (uint32_t)INT_MAX ? INT_MAX : (int)timeout_ms;
    int r = poll(&pf, 1, ms);
    if (r < 0) {
        return neg_errno();
    }
    if ((pf.revents & POLLNVAL) != 0) {
        return -(int64_t)EBADF;
    }
    return (int64_t)r;
}

const punix_sys_t punix_sys_libc = {s_socket, s_bind,        s_listen, s_connect, s_lstat_kind, s_mkdir_priv,
                                    s_chmod,  s_rename,      s_rename_move, s_unlink, s_rmdir,    s_accept,
                                    s_recv,   s_send,        s_close,  s_wait,    s_wait_fd};
