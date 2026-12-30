#include <errno.h>
#include <stdint.h>

#include "lib/base/core/narrow.h"
#include "lib/io/posix_net/posix_net.h"
#include "lib/io/posix_net/src/look_up.h"

typedef struct pnet_dial_t {
    const pnet_addr_t *addr;
    uint16_t port;
    uint64_t deadline_ms;
} pnet_dial_t;

typedef enum { STEP_DONE = 0, STEP_WAIT, STEP_RETRY, STEP_FAIL } step_rc_t;

static bool net_setup_ops_ok(const pnet_sys_t *sys) {
    return sys->resolve != NULL && sys->socket != NULL && sys->connect != NULL && sys->so_error != NULL;
}

static bool net_io_ops_ok(const pnet_sys_t *sys) {
    return sys->poll != NULL && sys->send != NULL && sys->recv != NULL && sys->close != NULL && sys->now_ms != NULL;
}

bool pnet_init(pnet_t *p, const pnet_sys_t *sys, void *sys_ctx) {
    if (p == NULL || sys == NULL || !net_setup_ops_ok(sys) || !net_io_ops_ok(sys)) {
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

static bool poll_timeout_of(const pnet_t *p, uint64_t deadline_ms, int64_t *timeout_ms) {
    if (deadline_ms == PORTS_NO_DEADLINE) {
        *timeout_ms = -1;
        return true;
    }
    uint64_t now = now_of(p);
    if (now >= deadline_ms) {
        return false;
    }
    uint64_t left = deadline_ms - now;
    *timeout_ms = (int64_t)(left < INT32_MAX ? left : INT32_MAX);
    return true;
}

static pnet_rc_t wait_fd(const pnet_t *p, int fd, uint32_t events, uint64_t deadline_ms) {
    for (;;) {
        int64_t timeout_ms = -1;
        if (!poll_timeout_of(p, deadline_ms, &timeout_ms)) {
            return PNET_E_TIMEOUT;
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

static pnet_rc_t try_addr(const pnet_t *p, pnet_dial_t dial, int *fd_out) {
    int64_t s = p->sys->socket(p->sys_ctx, dial.addr->family);
    int fd = -1;
    if (s < 0 || !core_narrow_i32(s, &fd)) {
        return PNET_E_NET;
    }
    say(p, PNET_TRYING, dial.addr);
    pnet_rc_t rc = end_connect(p, fd, p->sys->connect(p->sys_ctx, fd, dial.addr, dial.port), dial.deadline_ms);
    if (rc == PNET_OK) {
        say(p, PNET_REACHED, dial.addr);
        *fd_out = fd;
    } else {
        (void)p->sys->close(p->sys_ctx, fd);
    }
    return rc;
}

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

static bool find_addrs(const pnet_t *p, const char *name, pnet_addr_t *addrs, size_t *n) {
    const pnet_addr_t *known = p->watch != NULL ? p->watch->known(p->watch->ctx, name) : NULL;
    bool found = true;
    *n = 1u;
    if (known != NULL) {
        addrs[0] = *known;
    } else {
        say(p, PNET_LOOKING, NULL);
        found = p->sys->resolve(p->sys_ctx, name, (pnet_addr_buf_t){addrs, PNET_ADDR_MAX}, n) >= 0 && *n > 0u;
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

static bool has_time(const pnet_t *p, uint64_t deadline_ms) {
    const uint64_t left_ms = time_left(p, deadline_ms);
    pnet_look_up_most(left_ms);
    return left_ms > 0;
}

static bool connect_args_ok(const pnet_t *p, core_str_t host, uint16_t port, char *name) {
    return p != NULL && host.ptr != NULL && host.len > 0u && host.len <= PNET_HOST_MAX && port != 0u &&
           copy_host(name, host);
}

static pnet_rc_t connect_addrs(pnet_t *p, const pnet_addr_t *addrs, size_t count, pnet_dial_t base) {
    for (size_t i = 0; i < count; i++) {
        int fd = -1;
        pnet_dial_t dial = {&addrs[i], base.port, base.deadline_ms};
        pnet_rc_t rc = try_addr(p, dial, &fd);
        if (rc == PNET_OK) {
            p->fd = fd;
            return PNET_OK;
        }
        if (rc == PNET_E_TIMEOUT) {
            return PNET_E_TIMEOUT;
        }
    }
    return PNET_E_NET;
}

pnet_rc_t pnet_connect(pnet_t *p, core_str_t host, uint16_t port, uint64_t deadline_ms) {
    char name[PNET_HOST_MAX + 1u];
    pnet_addr_t addrs[PNET_ADDR_MAX];
    size_t n = 0;
    if (!connect_args_ok(p, host, port, name)) {
        return PNET_E_ARG;
    }
    if (p->fd >= 0) {
        return PNET_E_OPEN;
    }
    if (!has_time(p, deadline_ms)) {
        return PNET_E_TIMEOUT;
    }
    if (!find_addrs(p, name, addrs, &n)) {
        return PNET_E_NET;
    }
    return connect_addrs(p, addrs, n, (pnet_dial_t){NULL, port, deadline_ms});
}

static step_rc_t send_step(const pnet_t *p, const unsigned char *data, size_t len, size_t *sent) {
    int64_t r = p->sys->send(p->sys_ctx, p->fd, data + *sent, len - *sent);
    if (r == -EINTR) {
        return STEP_RETRY;
    }
    if (r >= 0) {
        *sent += (size_t)r;
        return *sent >= len ? STEP_DONE : STEP_WAIT;
    }
    return r == -EAGAIN ? STEP_WAIT : STEP_FAIL;
}

static pnet_rc_t send_loop(const pnet_t *p, const unsigned char *data, size_t len, uint64_t deadline_ms) {
    size_t sent = 0;
    for (;;) {
        step_rc_t step = send_step(p, data, len, &sent);
        if (step == STEP_DONE) return PNET_OK;
        if (step == STEP_FAIL) return PNET_E_NET;
        if (step == STEP_WAIT) {
            pnet_rc_t w = wait_fd(p, p->fd, PNET_POLL_OUT, deadline_ms);
            if (w != PNET_OK) return w;
        }
    }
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
    return send_loop(p, buf, len, deadline_ms);
}

static step_rc_t recv_step(const pnet_t *p, pnet_room_t room, size_t *n, pnet_rc_t *done_rc) {
    int64_t r = p->sys->recv(p->sys_ctx, p->fd, room.data, room.cap);
    if (r > 0) {
        *n = (size_t)r;
        *done_rc = PNET_OK;
        return STEP_DONE;
    }
    if (r == 0) {
        *n = 0u;
        *done_rc = PNET_PEER_CLOSED;
        return STEP_DONE;
    }
    if (r == -EINTR) {
        return STEP_RETRY;
    }
    return r == -EAGAIN ? STEP_WAIT : STEP_FAIL;
}

static pnet_rc_t recv_loop(const pnet_t *p, pnet_room_t room, size_t *n, uint64_t deadline_ms) {
    for (;;) {
        pnet_rc_t done_rc = PNET_OK;
        step_rc_t step = recv_step(p, room, n, &done_rc);
        if (step == STEP_DONE) return done_rc;
        if (step == STEP_FAIL) return PNET_E_NET;
        if (step == STEP_WAIT) {
            pnet_rc_t w = wait_fd(p, p->fd, PNET_POLL_IN, deadline_ms);
            if (w != PNET_OK) return w;
        }
    }
}

pnet_rc_t pnet_recv(pnet_t *p, pnet_room_t room, size_t *n, uint64_t deadline_ms) {
    if (p == NULL || room.data == NULL || room.cap == 0u || n == NULL) {
        return PNET_E_ARG;
    }
    if (p->fd < 0) {
        return PNET_E_CLOSED;
    }
    return recv_loop(p, room, n, deadline_ms);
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

typedef struct drain_out_t {
    size_t total;
    pnet_rc_t rc;
} drain_out_t;

static bool drain_step(const pnet_t *p, unsigned char *scratch, size_t left, drain_out_t *out) {
    size_t want = left < PNET_DRAIN_CHUNK ? left : PNET_DRAIN_CHUNK;
    int64_t r = p->sys->recv(p->sys_ctx, p->fd, scratch, want);
    if (r > 0) {
        out->total += (size_t)r;
        return true;
    }
    if (r == -EINTR) {
        return true;
    }
    out->rc = r == 0 ? PNET_PEER_CLOSED : (r == -EAGAIN ? PNET_OK : PNET_E_NET);
    return false;
}

pnet_rc_t pnet_drain(pnet_t *p, size_t max, size_t *removed) {
    unsigned char scratch[PNET_DRAIN_CHUNK];
    if (p == NULL) return PNET_E_ARG;
    if (p->fd < 0) return PNET_E_CLOSED;
    drain_out_t out = {0u, PNET_OK};
    while (out.total < max && drain_step(p, scratch, max - out.total, &out)) {
    }
    if (removed != NULL) *removed = out.total;
    return out.rc;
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
    return map_rc(pnet_recv(p, (pnet_room_t){buf, cap}, n, p != NULL ? p->deadline_ms : PORTS_NO_DEADLINE));
}

static ports_stream_err_t s_close(void *ctx) { return map_rc(pnet_close(ctx)); }

static const ports_stream_ops_t k_ops = {s_connect, s_write, s_read, s_close};

ports_stream_t pnet_stream_port(pnet_t *p) {
    ports_stream_t s = {&k_ops, p};
    return s;
}
