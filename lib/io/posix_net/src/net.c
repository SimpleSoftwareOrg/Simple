/* posix_net: TCP client connections over a seam table, one absolute deadline per call. See posix_net.h. */
#include <errno.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/io/posix_net/posix_net.h"
#include "lib/io/posix_net/src/look_up.h"

typedef struct pnet_goal {
    uint64_t deadline_ms;
    uint16_t port;
} pnet_goal;

bool pnet_init(pnet_t *p, const pnet_sys_t *sys, void *sys_ctx) {
    if (p == NULL || sys == NULL || sys->resolve == NULL || sys->socket == NULL || sys->connect == NULL ||
        sys->so_error == NULL || sys->poll == NULL || sys->send == NULL || sys->recv == NULL ||
        sys->close == NULL || sys->now_ms == NULL) {
        return false;
    }
    p->sys = sys;
    p->sys_ctx = sys_ctx;
    p->watch = NULL;
    p->deadline_ms = PORTS_NO_DEADLINE;
    p->fd = -1;
    return true;
}

bool pnet_init_watched(pnet_t *p, const pnet_sys_t *sys, void *sys_ctx, const pnet_watch_t *watch) {
    if (watch == NULL || watch->clock.ops == NULL || watch->clock.ops->now_ms == NULL || watch->known == NULL ||
        watch->said == NULL || !pnet_init(p, sys, sys_ctx)) {
        return false;
    }
    p->watch = watch;
    return true;
}

bool pnet_init_real(pnet_t *p) { return pnet_init(p, &pnet_sys_libc, NULL); }

bool pnet_is_open(const pnet_t *p) { return p != NULL && p->fd >= 0; }

int32_t pnet_fd(const pnet_t *p) { return pnet_is_open(p) ? p->fd : -1; }

static uint64_t now_of(const pnet_t *p) {
    if (p->watch != NULL) {
        return p->watch->clock.ops->now_ms(p->watch->clock.ctx);
    }
    return p->sys->now_ms(p->sys_ctx);
}

static void say(const pnet_t *p, pnet_step_t step, const pnet_addr_t *addr) {
    if (p->watch != NULL) {
        p->watch->said(p->watch->ctx, step, addr);
    }
}

/* WAIT of the header: ready (PNET_OK), PNET_E_TIMEOUT or PNET_E_NET. */
static pnet_rc_t wait_fd(const pnet_t *p, int fd, uint32_t events, uint64_t deadline_ms) {
    for (;;) {
        int64_t timeout_ms = -1;
        if (deadline_ms != PORTS_NO_DEADLINE) {
            uint64_t t = now_of(p);
            if (t >= deadline_ms) {
                return PNET_E_TIMEOUT;
            }
            timeout_ms = (int64_t)(deadline_ms - t < INT32_MAX ? deadline_ms - t : INT32_MAX);
        }
        int64_t r = p->sys->poll(p->sys_ctx, fd, events, timeout_ms);
        if (r > 0) {
            return PNET_OK;
        }
        if (r == 0) {
            return PNET_E_TIMEOUT;
        }
        if (r != -EINTR) {
            return PNET_E_NET;
        }
    }
}

/* The end of a connect that returned c: PNET_OK, PNET_E_NET or PNET_E_TIMEOUT. The caller closes fd. */
static pnet_rc_t end_connect(const pnet_t *p, int fd, int64_t c, uint64_t deadline_ms) {
    pnet_rc_t rc = c == 0 ? PNET_OK : PNET_E_NET;
    if (c == -EINPROGRESS || c == -EINTR) {
        rc = wait_fd(p, fd, PNET_POLL_OUT, deadline_ms);
        if (rc == PNET_OK && p->sys->so_error(p->sys_ctx, fd) != 0) {
            rc = PNET_E_NET;
        }
    }
    return rc;
}

/* One address: PNET_OK (connected, *fd_out set), PNET_E_NET (failed, fd closed) or PNET_E_TIMEOUT (fd closed). */
static pnet_rc_t try_addr(const pnet_t *p, const pnet_addr_t *a, uint16_t port, uint64_t deadline_ms, int *fd_out) {
    int64_t s = p->sys->socket(p->sys_ctx, a->family);
    int fd = -1;
    if (s < 0 || !core_narrow_i32(s, &fd)) {
        return PNET_E_NET;
    }
    say(p, PNET_TRYING, a);
    pnet_rc_t rc = end_connect(p, fd, p->sys->connect(p->sys_ctx, fd, a, port), deadline_ms);
    if (rc == PNET_OK) {
        say(p, PNET_REACHED, a);
        *fd_out = fd;
    } else {
        (void)p->sys->close(p->sys_ctx, fd);
    }
    return rc;
}

/* Copy host into name (NUL-terminated); false when the host has a NUL byte. */
static bool copy_host(char *name, core_str_t host) {
    for (size_t i = 0; i < host.len; i++) {
        if (host.ptr[i] == '\0') {
            return false;
        }
        name[i] = host.ptr[i];
    }
    name[host.len] = '\0';
    return true;
}

/* The addresses to try, at most PNET_ADDR_MAX; false when there is none. */
static bool find_addrs(const pnet_t *p, const char *name, pnet_addr_t *addrs, size_t *n) {
    const pnet_addr_t *known = p->watch != NULL ? p->watch->known(p->watch->ctx, name) : NULL;
    bool found = true;
    *n = 1u;
    if (known != NULL) {
        addrs[0] = *known;
    } else {
        say(p, PNET_LOOKING, NULL);
        found = p->sys->resolve(p->sys_ctx, name, addrs, PNET_ADDR_MAX, n) >= 0 && *n > 0u;
        pnet_look_up_most(UINT64_MAX);
    }
    say(p, PNET_FOUND, NULL);
    return found;
}

static uint64_t time_left(const pnet_t *p, uint64_t deadline_ms) {
    const uint64_t now = deadline_ms == PORTS_NO_DEADLINE ? 0 : now_of(p);
    if (deadline_ms == PORTS_NO_DEADLINE) return UINT64_MAX;
    return now < deadline_ms ? deadline_ms - now : 0;
}

static bool is_name(core_str_t host) {
    return host.ptr != NULL && host.len > 0u && host.len <= PNET_HOST_MAX;
}

static pnet_rc_t connect_one_of(pnet_t *p, const pnet_addr_t *addrs, size_t n, const pnet_goal *goal) {
    for (size_t i = 0; i < n; i++) {
        int fd;
        pnet_rc_t rc = try_addr(p, &addrs[i], goal->port, goal->deadline_ms, &fd);
        if (rc == PNET_OK) p->fd = fd;
        if (rc == PNET_OK || rc == PNET_E_TIMEOUT) return rc;
    }
    return PNET_E_NET;
}

pnet_rc_t pnet_connect(pnet_t *p, core_str_t host, uint16_t port, uint64_t deadline_ms) {
    const pnet_goal goal = {.deadline_ms = deadline_ms, .port = port};
    char name[PNET_HOST_MAX + 1u];
    pnet_addr_t addrs[PNET_ADDR_MAX];
    size_t n;
    uint64_t left_ms;
    if (p == NULL || !is_name(host) || port == 0u || !copy_host(name, host)) return PNET_E_ARG;
    if (p->fd >= 0) return PNET_E_OPEN;
    left_ms = time_left(p, deadline_ms);
    if (left_ms == 0) return PNET_E_TIMEOUT;
    pnet_look_up_most(left_ms);
    return find_addrs(p, name, addrs, &n) ? connect_one_of(p, addrs, n, &goal) : PNET_E_NET;
}

pnet_rc_t pnet_send(pnet_t *p, const void *buf, size_t len, uint64_t deadline_ms) {
    if (p == NULL || (buf == NULL && len > 0u)) {
        return PNET_E_ARG;
    }
    if (len == 0u) {
        return PNET_OK;
    }
    if (p->fd < 0) {
        return PNET_E_CLOSED;
    }
    const unsigned char *b = buf;
    size_t sent = 0;
    for (;;) {
        int64_t r = p->sys->send(p->sys_ctx, p->fd, b + sent, len - sent);
        if (r == -EINTR) {
            continue;
        }
        if (r >= 0) {
            sent += (size_t)r;
            if (sent >= len) {
                return PNET_OK;
            }
        } else if (r != -EAGAIN) {
            return PNET_E_NET;
        }
        pnet_rc_t w = wait_fd(p, p->fd, PNET_POLL_OUT, deadline_ms);
        if (w != PNET_OK) {
            return w;
        }
    }
}

pnet_rc_t pnet_recv(pnet_t *p, void *buf, size_t cap, size_t *n, uint64_t deadline_ms) {
    if (p == NULL || buf == NULL || cap == 0u || n == NULL) {
        return PNET_E_ARG;
    }
    if (p->fd < 0) {
        return PNET_E_CLOSED;
    }
    for (;;) {
        int64_t r = p->sys->recv(p->sys_ctx, p->fd, buf, cap);
        if (r > 0) {
            *n = (size_t)r;
            return PNET_OK;
        }
        if (r == 0) {
            *n = 0u;
            return PNET_PEER_CLOSED;
        }
        if (r == -EINTR) {
            continue;
        }
        if (r != -EAGAIN) {
            return PNET_E_NET;
        }
        pnet_rc_t w = wait_fd(p, p->fd, PNET_POLL_IN, deadline_ms);
        if (w != PNET_OK) {
            return w;
        }
    }
}

pnet_rc_t pnet_wait(pnet_t *p, uint32_t events, uint64_t deadline_ms) {
    if (p == NULL || (events != PNET_POLL_IN && events != PNET_POLL_OUT)) {
        return PNET_E_ARG;
    }
    if (p->fd < 0) {
        return PNET_E_CLOSED;
    }
    return wait_fd(p, p->fd, events, deadline_ms);
}

pnet_rc_t pnet_drain(pnet_t *p, size_t max, size_t *removed) {
    unsigned char scratch[PNET_DRAIN_CHUNK];
    size_t total = 0;
    if (p == NULL) {
        return PNET_E_ARG;
    }
    if (p->fd < 0) {
        return PNET_E_CLOSED;
    }
    pnet_rc_t rc = PNET_OK;
    while (total < max) {
        size_t want = max - total < PNET_DRAIN_CHUNK ? max - total : PNET_DRAIN_CHUNK;
        int64_t r = p->sys->recv(p->sys_ctx, p->fd, scratch, want);
        if (r > 0) {
            total += (size_t)r;
        } else if (r == 0) {
            rc = PNET_PEER_CLOSED;
            break;
        } else if (r != -EINTR) {
            rc = r == -EAGAIN ? PNET_OK : PNET_E_NET;
            break;
        }
    }
    if (removed != NULL) {
        *removed = total;
    }
    return rc;
}

pnet_rc_t pnet_close(pnet_t *p) {
    if (p == NULL) {
        return PNET_E_ARG;
    }
    if (p->fd < 0) {
        return PNET_E_CLOSED;
    }
    (void)p->sys->close(p->sys_ctx, p->fd);
    p->fd = -1;
    p->deadline_ms = PORTS_NO_DEADLINE;
    return PNET_OK;
}

static ports_stream_err_t map_rc(pnet_rc_t rc) {
    switch (rc) {
    case PNET_OK:
    case PNET_PEER_CLOSED:
        return PORTS_STREAM_OK;
    case PNET_E_ARG:
        return PORTS_STREAM_E_ARG;
    case PNET_E_CLOSED:
        return PORTS_STREAM_E_CLOSED;
    case PNET_E_TIMEOUT:
        return PORTS_STREAM_E_TIMEOUT;
    case PNET_E_OPEN:
    case PNET_E_NET:
    default:
        return PORTS_STREAM_E_NET;
    }
}

static ports_stream_err_t s_connect(void *ctx, core_str_t host, uint16_t port, uint64_t deadline_ms) {
    pnet_t *p = ctx;
    pnet_rc_t rc = pnet_connect(p, host, port, deadline_ms);
    if (rc == PNET_OK) {
        p->deadline_ms = deadline_ms;
    }
    return map_rc(rc);
}

static ports_stream_err_t s_write(void *ctx, const void *buf, size_t len) {
    pnet_t *p = ctx;
    return map_rc(pnet_send(p, buf, len, p != NULL ? p->deadline_ms : PORTS_NO_DEADLINE));
}

static ports_stream_err_t s_read(void *ctx, void *buf, size_t cap, size_t *n) {
    pnet_t *p = ctx;
    return map_rc(pnet_recv(p, buf, cap, n, p != NULL ? p->deadline_ms : PORTS_NO_DEADLINE));
}

static ports_stream_err_t s_close(void *ctx) { return map_rc(pnet_close(ctx)); }

static const ports_stream_ops_t k_ops = {s_connect, s_write, s_read, s_close};

ports_stream_t pnet_stream_port(pnet_t *p) {
    ports_stream_t s = {&k_ops, p};
    return s;
}
