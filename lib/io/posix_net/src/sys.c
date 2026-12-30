#define _POSIX_C_SOURCE 200809L
#define _DEFAULT_SOURCE
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

#include "lib/base/core/bytes.h"
#include "lib/base/core/narrow.h"
#include "lib/base/core/units.h"
#include "lib/io/posix_net/posix_net.h"
#include "lib/io/posix_net/posix_net_pair.h"
#include "lib/io/posix_net/src/look_up.h"

_Static_assert(sizeof(struct sockaddr_in) == sizeof(struct sockaddr), "ipv4 sockaddr matches sockaddr");

static int64_t neg_errno(void) { return errno != 0 ? -(int64_t)errno : -(int64_t)EIO; }

static int64_t gai_errno(int gai) {
    if (gai == EAI_SYSTEM) {
        return neg_errno();
    }
    return gai == EAI_AGAIN ? -(int64_t)EHOSTUNREACH : -(int64_t)ENOENT;
}

static bool store_v4(const struct addrinfo *ai, pnet_addr_t *out) {
    struct sockaddr_in sa;
    if (ai->ai_addrlen < sizeof sa) {
        return false;
    }
    memcpy(&sa, ai->ai_addr, sizeof sa);
    out->family = PNET_V4;
    memcpy(out->ip, &sa.sin_addr, sizeof sa.sin_addr);
    return true;
}

static bool store_v6(const struct addrinfo *ai, pnet_addr_t *out) {
    struct sockaddr_in6 sa6;
    if (ai->ai_addrlen < sizeof sa6) {
        return false;
    }
    memcpy(&sa6, ai->ai_addr, sizeof sa6);
    out->family = PNET_V6;
    memcpy(out->ip, &sa6.sin6_addr, sizeof sa6.sin6_addr);
    return true;
}

static bool store_addr(const struct addrinfo *ai, pnet_addr_t *out) {
    memset(out, 0, sizeof *out);
    if (ai->ai_family == AF_INET) {
        return store_v4(ai, out);
    }
    if (ai->ai_family == AF_INET6) {
        return store_v6(ai, out);
    }
    return false;
}

static int64_t look_up(int family, const char *host, struct addrinfo **list) {
    struct addrinfo hints;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = family;
    hints.ai_socktype = SOCK_STREAM;
    pnet_look_up_times before;
    pnet_look_up_begins(&before);
    int rc = getaddrinfo(host, NULL, &hints, list);
    pnet_look_up_ends(&before);
    return rc == 0 ? 0 : gai_errno(rc);
}

static size_t store_list(struct addrinfo *list, pnet_addr_t *out, size_t cap) {
    size_t count = 0;
    for (const struct addrinfo *ai = list; ai != NULL && count < cap; ai = ai->ai_next) {
        if (store_addr(ai, &out[count])) {
            count++;
        }
    }
    freeaddrinfo(list);
    return count;
}

static int family_for(const char *host) {
    return pnet_look_up_is_short() && strchr(host, ':') == NULL ? AF_INET : AF_UNSPEC;
}

static int64_t s_resolve(void *ctx, const char *host, pnet_addr_buf_t dest, size_t *n) {
    (void)ctx;
    struct addrinfo *list = NULL;
    int64_t rc = look_up(family_for(host), host, &list);
    if (rc != 0) {
        return rc;
    }
    size_t count = store_list(list, dest.out, dest.cap);
    if (count == 0u) {
        return -(int64_t)ENOENT;
    }
    *n = count;
    return 0;
}

int64_t pnet_resolve_v4(const char *host, pnet_addr_t *out, size_t cap, size_t *count) {
    struct addrinfo *list = NULL;
    int64_t rc = look_up(AF_INET, host, &list);
    if (rc != 0) {
        return rc;
    }
    *count = store_list(list, out, cap);
    return *count == 0u ? -(int64_t)ENOENT : 0;
}

static int64_t s_socket(void *ctx, uint8_t family) {
    (void)ctx;
    int fd = socket(family == PNET_V6 ? AF_INET6 : AF_INET, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    return fd < 0 ? neg_errno() : (int64_t)fd;
}

static int connect_v4(int fd, const pnet_addr_t *addr, uint16_t port) {
    struct sockaddr_in sa;
    struct sockaddr raw;
    memset(&sa, 0, sizeof sa);
    sa.sin_family = AF_INET;
    core_store_be16((unsigned char *)&sa.sin_port, port);
    memcpy(&sa.sin_addr, addr->ip, sizeof sa.sin_addr);
    memcpy(&raw, &sa, sizeof raw);
    return connect(fd, &raw, sizeof raw);
}

static int connect_v6(int fd, const pnet_addr_t *addr, uint16_t port) {
    struct sockaddr_in6 sa;
    memset(&sa, 0, sizeof sa);
    sa.sin6_family = AF_INET6;
    core_store_be16((unsigned char *)&sa.sin6_port, port);
    memcpy(&sa.sin6_addr, addr->ip, sizeof sa.sin6_addr);
    return connect(fd, (const struct sockaddr *)(const void *)&sa, sizeof sa);
}

static void send_small_writes_at_once(int fd) {
    const int enabled = 1;
    (void)setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &enabled, sizeof enabled);
}

static int64_t s_connect(void *ctx, int fd, const pnet_addr_t *addr, uint16_t port) {
    (void)ctx;
    send_small_writes_at_once(fd);
    int rc = addr->family == PNET_V6 ? connect_v6(fd, addr, port) : connect_v4(fd, addr, port);
    return rc == 0 ? 0 : neg_errno();
}

static int64_t s_so_error(void *ctx, int fd) {
    (void)ctx;
    int err = 0;
    socklen_t len = sizeof err;
    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &len) != 0) {
        return neg_errno();
    }
    return err;
}

static int64_t s_poll(void *ctx, int fd, uint32_t events, int64_t timeout_ms) {
    (void)ctx;
    struct pollfd pfd;
    pfd.fd = fd;
    pfd.events = events == PNET_POLL_OUT ? POLLOUT : POLLIN;
    pfd.revents = 0;
    int rc = poll(&pfd, 1, core_clamp_i32(timeout_ms));
    return rc < 0 ? neg_errno() : (int64_t)rc;
}

static int64_t s_send(void *ctx, int fd, const void *buf, size_t len) {
    (void)ctx;
    ssize_t n = send(fd, buf, len, MSG_NOSIGNAL);
    return n < 0 ? neg_errno() : (int64_t)n;
}

static int64_t s_recv(void *ctx, int fd, void *buf, size_t cap) {
    (void)ctx;
    ssize_t n = recv(fd, buf, cap, 0);
    return n < 0 ? neg_errno() : (int64_t)n;
}

static int64_t s_close(void *ctx, int fd) {
    (void)ctx;
    return close(fd) == 0 ? 0 : neg_errno();
}

static uint64_t s_now(void *ctx) {
    (void)ctx;
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 1u;
    }
    return (uint64_t)ts.tv_sec * CORE_MILLIS_PER_SECOND + (uint64_t)ts.tv_nsec / CORE_NANOS_PER_MILLI + 1u;
}

const pnet_sys_t pnet_sys_libc = {s_resolve, s_socket, s_connect, s_so_error, s_poll, s_send, s_recv, s_close, s_now};
