#define _GNU_SOURCE
#include <errno.h>
#include <limits.h>
#include <poll.h>
#include <netinet/in.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#include "lib/base/core/bytes.h"
#include "lib/io/posix_listen/posix_listen.h"

static int64_t neg_errno(void) { return -(int64_t)errno; }

static int64_t s_socket(void *ctx) {
    (void)ctx;
    int fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    return fd < 0 ? neg_errno() : (int64_t)fd;
}

static int64_t s_reuse(void *ctx, int fd) {
    (void)ctx;
    int one = 1;
    return setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one) == 0 ? 0 : neg_errno();
}

_Static_assert(sizeof(struct sockaddr_in) == sizeof(struct sockaddr), "ipv4 sockaddr matches sockaddr");

static int64_t s_bind(void *ctx, int fd, const uint8_t ip[4], uint16_t port) {
    (void)ctx;
    struct sockaddr_in sa;
    struct sockaddr raw;
    memset(&sa, 0, sizeof sa);
    sa.sin_family = AF_INET;
    core_store_be16((unsigned char *)&sa.sin_port, port);
    memcpy(&sa.sin_addr, ip, sizeof sa.sin_addr);
    memcpy(&raw, &sa, sizeof raw);
    return bind(fd, &raw, sizeof raw) == 0 ? 0 : neg_errno();
}

static int64_t s_listen(void *ctx, int fd, int backlog) {
    (void)ctx;
    return listen(fd, backlog) == 0 ? 0 : neg_errno();
}

static int64_t s_getsockname(void *ctx, int fd, uint16_t *port) {
    (void)ctx;
    struct sockaddr raw;
    struct sockaddr_in sa;
    socklen_t len = sizeof raw;
    memset(&raw, 0, sizeof raw);
    if (getsockname(fd, &raw, &len) != 0) {
        return neg_errno();
    }
    if (len < sizeof sa) {
        return -(int64_t)EINVAL;
    }
    memcpy(&sa, &raw, sizeof sa);
    if (sa.sin_family != AF_INET) {
        return -(int64_t)EINVAL;
    }
    *port = core_load_be16((const unsigned char *)&sa.sin_port);
    return 0;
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

static int64_t poll_fds(struct pollfd *pf, size_t n, uint32_t timeout_ms) {
    int ms = timeout_ms > (uint32_t)INT_MAX ? INT_MAX : (int)timeout_ms;
    int r = poll(pf, (nfds_t)n, ms);
    if (r < 0) {
        return neg_errno();
    }
    for (size_t i = 0; i < n; i++) {
        if ((pf[i].revents & POLLNVAL) != 0) {
            return -(int64_t)EBADF;
        }
    }
    return (int64_t)r;
}

static int64_t s_wait(void *ctx, const int *fds, size_t n, uint32_t timeout_ms) {
    (void)ctx;
    struct pollfd pf[1u + PLIS_ROOM_CONN];
    if ((fds == NULL && n != 0u) || n > 1u + PLIS_ROOM_CONN) {
        return -(int64_t)EINVAL;
    }
    for (size_t i = 0; i < n; i++) {
        pf[i] = (struct pollfd){fds[i], POLLIN, 0};
    }
    return poll_fds(pf, n, timeout_ms);
}

static int64_t s_wait_fd(void *ctx, int fd, bool want_write, uint32_t timeout_ms) {
    (void)ctx;
    struct pollfd pf = {fd, want_write ? POLLOUT : POLLIN, 0};
    return poll_fds(&pf, 1u, timeout_ms);
}

const plis_sys_t plis_sys_libc = {s_socket, s_reuse, s_bind, s_listen, s_getsockname, s_accept, s_recv, s_send, s_close,
                                s_wait, s_wait_fd};
