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

static int64_t fill_sun(struct sockaddr_un *addr, const char *path) {
    if (path == NULL) {
        return -(int64_t)EINVAL;
    }
    size_t len = strlen(path);
    if (len == 0u || len > PUNIX_PATH_MAX || len >= sizeof(addr->sun_path)) {
        return -(int64_t)ENAMETOOLONG;
    }
    memset(addr, 0, sizeof *addr);
    addr->sun_family = AF_UNIX;
    memcpy(addr->sun_path, path, len + 1u);
    return 0;
}

static int64_t sys_socket(void *ctx) {
    (void)ctx;
    int sock_fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    return sock_fd < 0 ? neg_errno() : (int64_t)sock_fd;
}

static int64_t sys_bind(void *ctx, int sock_fd, const char *path) {
    (void)ctx;
    struct sockaddr_un addr;
    int64_t err = fill_sun(&addr, path);
    if (err < 0) {
        return err;
    }
    _Static_assert(sizeof(struct sockaddr_un) == 110u, "sockaddr_un size");
    return bind(sock_fd, &addr, sizeof addr) == 0 ? 0 : neg_errno();
}

static int64_t sys_listen(void *ctx, int sock_fd, int backlog) {
    (void)ctx;
    return listen(sock_fd, backlog) == 0 ? 0 : neg_errno();
}

static int64_t sys_connect(void *ctx, int sock_fd, const char *path) {
    (void)ctx;
    struct sockaddr_un addr;
    int64_t err = fill_sun(&addr, path);
    if (err < 0) {
        return err;
    }
    return connect(sock_fd, &addr, sizeof addr) == 0 ? 0 : neg_errno();
}

static int64_t sys_lstat_kind(void *ctx, const char *path) {
    (void)ctx;
    struct stat info;
    if (lstat(path, &info) != 0) {
        return neg_errno();
    }
    return S_ISSOCK(info.st_mode) ? PUNIX_KIND_SOCK : PUNIX_KIND_OTHER;
}

static int64_t sys_mkdir_priv(void *ctx, const char *path) {
    (void)ctx;
    return mkdir(path, S_IRWXU) == 0 ? 0 : neg_errno();
}

static int64_t sys_chmod(void *ctx, const char *path, uint32_t mode) {
    (void)ctx;
    return chmod(path, (mode_t)mode) == 0 ? 0 : neg_errno();
}

static int64_t sys_rename(void *ctx, const char *old_path, const char *new_path) {
    (void)ctx;
    if (link(old_path, new_path) != 0) {
        return neg_errno();
    }
    (void)unlink(old_path);
    return 0;
}

static int64_t sys_rename_move(void *ctx, const char *old_path, const char *new_path) {
    (void)ctx;
    return rename(old_path, new_path) == 0 ? 0 : neg_errno();
}

static int64_t sys_unlink(void *ctx, const char *path) {
    (void)ctx;
    return unlink(path) == 0 ? 0 : neg_errno();
}

static int64_t sys_rmdir(void *ctx, const char *path) {
    (void)ctx;
    return rmdir(path) == 0 ? 0 : neg_errno();
}

static int64_t sys_accept(void *ctx, int sock_fd) {
    (void)ctx;
    int conn_fd = accept4(sock_fd, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
    return conn_fd < 0 ? neg_errno() : (int64_t)conn_fd;
}

static int64_t sys_recv(void *ctx, int sock_fd, void *buf, size_t cap) {
    (void)ctx;
    ssize_t got = recv(sock_fd, buf, cap, 0);
    return got < 0 ? neg_errno() : (int64_t)got;
}

static int64_t sys_send(void *ctx, int sock_fd, const void *buf, size_t len) {
    (void)ctx;
    ssize_t put = send(sock_fd, buf, len, MSG_NOSIGNAL);
    return put < 0 ? neg_errno() : (int64_t)put;
}

static int64_t sys_close(void *ctx, int sock_fd) {
    (void)ctx;
    return close(sock_fd) == 0 ? 0 : neg_errno();
}

static int64_t check_nval(const struct pollfd *polls, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if ((polls[index].revents & POLLNVAL) != 0) {
            return -(int64_t)EBADF;
        }
    }
    return 0;
}

static int64_t sys_wait(void *ctx, const int *fds, size_t count, uint32_t timeout_ms) {
    (void)ctx;
    struct pollfd polls[PUNIX_MAX_CONN + 1u];
    if ((fds == NULL && count != 0u) || count > PUNIX_MAX_CONN + 1u) {
        return -(int64_t)EINVAL;
    }
    for (size_t index = 0; index < count; index++) {
        polls[index] = (struct pollfd){fds[index], POLLIN, 0};
    }
    int wait_ms = timeout_ms > (uint32_t)INT_MAX ? INT_MAX : (int)timeout_ms;
    int res = poll(polls, (nfds_t)count, wait_ms);
    if (res < 0) {
        return neg_errno();
    }
    int64_t bad = check_nval(polls, count);
    return bad < 0 ? bad : (int64_t)res;
}

static int64_t sys_wait_fd(void *ctx, int sock_fd, bool want_write, uint32_t timeout_ms) {
    (void)ctx;
    struct pollfd poll_one = {sock_fd, want_write ? POLLOUT : POLLIN, 0};
    int wait_ms = timeout_ms > (uint32_t)INT_MAX ? INT_MAX : (int)timeout_ms;
    int res = poll(&poll_one, 1, wait_ms);
    if (res < 0) {
        return neg_errno();
    }
    if ((poll_one.revents & POLLNVAL) != 0) {
        return -(int64_t)EBADF;
    }
    return (int64_t)res;
}

const punix_sys_t punix_sys_libc = {sys_socket, sys_bind,        sys_listen, sys_connect, sys_lstat_kind, sys_mkdir_priv,
                                    sys_chmod,  sys_rename,      sys_rename_move, sys_unlink, sys_rmdir,    sys_accept,
                                    sys_recv,   sys_send,        sys_close,  sys_wait,    sys_wait_fd};
