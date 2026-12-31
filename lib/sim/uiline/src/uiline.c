#include <errno.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/sim/uiline/src/uiline_internal.h"

bool uiline_init(uiline *line, simclock_t *clock, uint64_t seed) {
    if (line == NULL || clock == NULL) return false;
    memset(line, 0, sizeof *line);
    line->clock = clock;
    line->cuts = seed != 0;
    simrng_seed(&line->random, seed);
    return true;
}

uiline_sock *uiline_sock_at(uiline *line, int32_t handle, uint32_t *place) {
    for (uint32_t index = 0; index < UILINE_SOCKS; index++) {
        if (handle != UILINE_FIRST_SOCK + (int32_t)index || !line->socks[index].used) continue;
        *place = index;
        return &line->socks[index];
    }
    return NULL;
}

uiline_conn *uiline_conn_at(uiline *line, int32_t handle) {
    for (uint32_t index = 0; index < UILINE_CONNS; index++) {
        uiline_conn *conn = &line->conns[index];
        if (handle == UILINE_FIRST_CONN + (int32_t)index && conn->accepted && !conn->ended) return conn;
    }
    return NULL;
}

void uiline_settle(uiline_conn *conn) {
    if (conn->left && conn->ended) conn->person = 0;
}

static bool waits(const uiline_conn *conn, uint32_t sock) {
    return conn->person != 0 && !conn->accepted && !conn->ended && conn->sock == sock;
}

uiline_conn *uiline_waiting(uiline *line, uint32_t sock) {
    uiline_conn *first = NULL;
    for (uint32_t index = 0; index < UILINE_CONNS; index++) {
        uiline_conn *conn = &line->conns[index];
        if (!waits(conn, sock)) continue;
        if (first == NULL || conn->person < first->person) first = conn;
    }
    return first;
}

static void end_conn(uiline_conn *conn) {
    conn->ended = true;
    uiline_settle(conn);
}

void uiline_drop_sock(uiline *line, uint32_t sock) {
    line->socks[sock] = (uiline_sock){.used = false, .listening = false};
    for (uint32_t index = 0; index < UILINE_FILES; index++) {
        if (line->files[index].sock == sock) line->files[index].sock = UILINE_DEAD_SOCK;
    }
    for (uint32_t index = 0; index < UILINE_CONNS; index++) {
        if (waits(&line->conns[index], sock)) end_conn(&line->conns[index]);
    }
}

void uiline_crash(uiline *line) {
    if (line == NULL) return;
    for (uint32_t index = 0; index < UILINE_SOCKS; index++) uiline_drop_sock(line, index);
    for (uint32_t index = 0; index < UILINE_CONNS; index++) {
        if (line->conns[index].person != 0) end_conn(&line->conns[index]);
    }
}

static int64_t sys_socket(void *context) {
    uiline *line = context;
    for (uint32_t index = 0; index < UILINE_SOCKS; index++) {
        if (line->socks[index].used) continue;
        line->socks[index].used = true;
        return UILINE_FIRST_SOCK + (int64_t)index;
    }
    return -(int64_t)EMFILE;
}

static int64_t sys_listen(void *context, int32_t handle, int backlog) {
    uint32_t place = 0;
    uiline_sock *sock = uiline_sock_at(context, handle, &place);
    (void)backlog;
    if (sock == NULL) return -(int64_t)EBADF;
    sock->listening = true;
    return 0;
}

static int64_t sys_accept(void *context, int32_t handle) {
    uiline *line = context;
    uint32_t place = 0;
    const uiline_sock *sock = uiline_sock_at(line, handle, &place);
    uiline_conn *conn;
    if (sock == NULL) return -(int64_t)EBADF;
    if (!sock->listening) return -(int64_t)EINVAL;
    conn = uiline_waiting(line, place);
    if (conn == NULL) return -(int64_t)EAGAIN;
    conn->accepted = true;
    return UILINE_FIRST_CONN + (int64_t)(conn - line->conns);
}

static uint32_t least(size_t wanted, uint32_t most) {
    return core_at_most_u32(wanted, most);
}

static uint32_t piece(uiline *line, uint32_t most) {
    uint32_t cut;
    if (!line->cuts || most == 0) return most;
    cut = core_at_most_u32(simrng_below(&line->random, most), most);
    return cut + 1u;
}

static int64_t sys_recv(void *context, int32_t handle, void *bytes, size_t cap) {
    uiline *line = context;
    uiline_conn *conn = uiline_conn_at(line, handle);
    uint32_t len;
    if (conn == NULL) return -(int64_t)EBADF;
    if (conn->said.len == 0) {
        if (conn->reset) return -(int64_t)ECONNRESET;
        return conn->left ? 0 : -(int64_t)EAGAIN;
    }
    len = piece(line, least(cap, conn->said.len));
    uiline_ring_take(&conn->said, bytes, len);
    return len;
}

static int64_t sys_send(void *context, int32_t handle, const void *bytes, size_t count) {
    uiline *line = context;
    uiline_conn *conn = uiline_conn_at(line, handle);
    uint32_t len;
    if (conn == NULL) return -(int64_t)EBADF;
    if (conn->left) return -(int64_t)EPIPE;
    if (conn->told.len == UILINE_RING_BYTES) return -(int64_t)EAGAIN;
    len = piece(line, least(count, UILINE_RING_BYTES - conn->told.len));
    uiline_ring_put(&conn->told, bytes, len);
    return len;
}

static int64_t sys_close(void *context, int32_t handle) {
    uiline *line = context;
    uiline_conn *conn = uiline_conn_at(line, handle);
    uint32_t place = 0;
    if (conn != NULL) {
        end_conn(conn);
        return 0;
    }
    if (uiline_sock_at(line, handle, &place) == NULL) return -(int64_t)EBADF;
    uiline_drop_sock(line, place);
    return 0;
}

static const punix_sys_t line_table = {
    .socket = sys_socket, .bind = uiline_sys_bind, .listen = sys_listen, .connect = uiline_sys_connect,
    .lstat_kind = uiline_sys_lstat, .mkdir_priv = uiline_sys_mkdir, .chmod = uiline_sys_chmod,
    .rename = uiline_sys_rename, .rename_move = uiline_sys_move, .unlink = uiline_sys_unlink,
    .rmdir = uiline_sys_rmdir, .accept = sys_accept, .recv = sys_recv, .send = sys_send, .close = sys_close,
    .wait_readable = uiline_sys_wait, .wait_fd = uiline_sys_wait_one};

const punix_sys_t *uiline_table(void) {
    return &line_table;
}
