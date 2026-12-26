#include "lib/sim/uiline/src/uiline_internal.h"

typedef struct watchset {
    const int32_t *handles;
    size_t count;
    bool want_write;
} watchset;

static bool conn_ready(const uiline_conn *conn, bool want_write) {
    if (conn->left) return true;
    return want_write ? conn->told.len < UILINE_RING_BYTES : conn->said.len > 0;
}

static bool ready(uiline *line, int32_t handle, bool want_write) {
    const uiline_conn *conn = uiline_conn_at(line, handle);
    uint32_t place = 0;
    const uiline_sock *sock = uiline_sock_at(line, handle, &place);
    if (sock != NULL && sock->listening) return uiline_waiting(line, place) != NULL;
    return conn == NULL || conn_ready(conn, want_write);
}

static int64_t wait_on(uiline *line, const watchset *set, uint32_t timeout_ms) {
    int64_t count = 0;
    for (size_t index = 0; index < set->count; index++) {
        if (ready(line, set->handles[index], set->want_write)) count++;
    }
    if (count == 0) simclock_advance(line->clock, timeout_ms);
    return count;
}

int64_t uiline_sys_wait(void *context, const int32_t *handles, size_t count, uint32_t timeout_ms) {
    watchset set = {.handles = handles, .count = count};
    return wait_on(context, &set, timeout_ms);
}

int64_t uiline_sys_wait_one(void *context, int32_t handle, bool want_write, uint32_t timeout_ms) {
    watchset set = {.handles = &handle, .count = 1, .want_write = want_write};
    return wait_on(context, &set, timeout_ms);
}
