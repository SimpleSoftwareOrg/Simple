#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/reqtime/src/reqtime_internal.h"

static reqtime_conn *conn_of(reqtime_line *line, int32_t descriptor) {
    for (uint32_t index = 0; index < PLIS_ROOM_CONN; index++) {
        reqtime_conn *conn = &line->conns[index];
        if (conn->used && conn->descriptor == descriptor) return conn;
    }
    return NULL;
}

static void conn_open(reqtime_line *line, int32_t descriptor, uint32_t unseen_us) {
    for (uint32_t index = 0; index < PLIS_ROOM_CONN; index++) {
        reqtime_conn *conn = &line->conns[index];
        if (conn->used) continue;
        memset(conn, 0, sizeof *conn);
        conn->used = true;
        conn->descriptor = descriptor;
        conn->unseen_us = unseen_us;
        return;
    }
}

static uint32_t plus_bytes(uint32_t bytes, int64_t more) {
    return core_at_most_u32((uint64_t)bytes + (uint64_t)more, UINT32_MAX);
}

static void take_lead(reqtime_conn *conn, const char *bytes, size_t len) {
    for (size_t index = 0; index < len && conn->lead_bytes < REQTIME_LEAD_BYTES; index++) {
        conn->lead[conn->lead_bytes] = bytes[index];
        conn->lead_bytes++;
    }
}

static void conn_took(reqtime_line *line, int32_t descriptor, core_str_t bytes) {
    reqtime_conn *conn = conn_of(line, descriptor);
    if (conn == NULL || conn->answered) return;
    conn->whole = reqtime_look(&line->times->book);
    conn->begun = conn->whole;
    conn->bytes_in = plus_bytes(conn->bytes_in, (int64_t)bytes.len);
    take_lead(conn, bytes.ptr, bytes.len);
}

static void conn_answers(reqtime_line *line, reqtime_conn *conn, core_str_t bytes) {
    if (!conn->answered) {
        conn->first = reqtime_look(&line->times->book);
        conn->last_us = conn->first.at_us;
        reqtime_answer_head(conn, bytes);
    }
    conn->answered = true;
    if (line->kind == TIMEROW_CALL) conn->failed = reqtime_tool_failed(bytes);
}

static timerow_end ended(const reqtime_conn *conn) {
    if (!conn->answered || conn->bytes_out == 0) return TIMEROW_UNANSWERED;
    if (conn->wanted == 0) return TIMEROW_UNKNOWN;
    return conn->bytes_out >= conn->wanted ? TIMEROW_WHOLE : TIMEROW_CUT;
}

static void conn_ends(reqtime_line *line, reqtime_conn *conn) {
    reqtime *times = line->times;
    timerow row = conn->named;
    if (!conn->answered) conn->first = reqtime_look(&times->book);
    if (!conn->answered) conn->last_us = conn->first.at_us;
    row.kind = (line->kind == TIMEROW_PAGE ? reqtime_page_kind((core_str_t){conn->lead, conn->lead_bytes}) : line->kind) & UINT8_MAX;
    row.ended = ended(conn) & UINT8_MAX;
    row.status = conn->status;
    row.failed = conn->failed ? 1 : 0;
    row.bytes_in = conn->bytes_in;
    row.bytes_out = conn->bytes_out;
    row.whole_us = reqtime_between(conn->whole.at_us, conn->last_us);
    row.wait_us = reqtime_between(conn->whole.at_us, conn->begun.at_us);
    row.send_us = reqtime_between(conn->first.at_us, conn->last_us);
    row.longest_us = conn->unseen_us;
    reqtime_spread(&row, &conn->begun, &conn->first);
    reqtime_date(times, &row, conn->whole.at_us);
    reqtime_put(&times->store, &row);
}

static int64_t line_socket(void *context) {
    const reqtime_line *line = context;
    return line->inner.sys->socket(line->inner.sys_ctx);
}

static int64_t line_reuse_addr(void *context, int descriptor) {
    const reqtime_line *line = context;
    return line->inner.sys->reuse_addr(line->inner.sys_ctx, descriptor);
}

static int64_t line_bind(void *context, int descriptor, const uint8_t address[4], uint16_t port) {
    const reqtime_line *line = context;
    return line->inner.sys->bind(line->inner.sys_ctx, descriptor, address, port);
}

static int64_t line_listen(void *context, int descriptor, int backlog) {
    const reqtime_line *line = context;
    return line->inner.sys->listen(line->inner.sys_ctx, descriptor, backlog);
}

static int64_t line_getsockname(void *context, int descriptor, uint16_t *port) {
    const reqtime_line *line = context;
    return line->inner.sys->getsockname(line->inner.sys_ctx, descriptor, port);
}

static int64_t line_accept(void *context, int descriptor) {
    reqtime_line *line = context;
    int64_t accepted = line->inner.sys->accept(line->inner.sys_ctx, descriptor);
    uint64_t now = reqtime_look(&line->times->book).at_us;
    if (accepted >= 0) conn_open(line, core_clamp_i32(accepted), line->looked_us == 0 ? 0 : reqtime_between(line->looked_us, now));
    if (accepted < 0) line->looked_us = now;
    return accepted;
}

static int64_t line_recv(void *context, int descriptor, void *bytes, size_t capacity) {
    reqtime_line *line = context;
    int64_t got = line->inner.sys->recv(line->inner.sys_ctx, descriptor, bytes, capacity);
    if (got > 0) conn_took(line, descriptor, (core_str_t){bytes, (size_t)got});
    return got;
}

static int64_t line_send(void *context, int descriptor, const void *bytes, size_t len) {
    reqtime_line *line = context;
    reqtime_conn *conn = conn_of(line, descriptor);
    int64_t sent;
    if (conn != NULL) conn_answers(line, conn, (core_str_t){bytes, len});
    sent = line->inner.sys->send(line->inner.sys_ctx, descriptor, bytes, len);
    if (conn == NULL || sent <= 0) return sent;
    conn->bytes_out = plus_bytes(conn->bytes_out, sent);
    conn->last_us = reqtime_look(&line->times->book).at_us;
    return sent;
}

static int64_t line_close(void *context, int descriptor) {
    reqtime_line *line = context;
    reqtime_conn *conn = conn_of(line, descriptor);
    if (conn != NULL && conn->bytes_in > 0) conn_ends(line, conn);
    if (conn != NULL) conn->used = false;
    return line->inner.sys->close(line->inner.sys_ctx, descriptor);
}

static int64_t line_wait_readable(void *context, const int *descriptors, size_t count, uint32_t timeout_ms) {
    reqtime_line *line = context;
    reqtime_class was;
    int64_t ready;
    if (timeout_ms == 0) return line->inner.sys->wait_readable(line->inner.sys_ctx, descriptors, count, timeout_ms);
    was = reqtime_enter(&line->times->book, REQTIME_STILL);
    ready = line->inner.sys->wait_readable(line->inner.sys_ctx, descriptors, count, timeout_ms);
    reqtime_leave(&line->times->book, was);
    line->looked_us = line->times->book.sums.at_us;
    return ready;
}

static int64_t line_wait_fd(void *context, int descriptor, bool want_write, uint32_t timeout_ms) {
    reqtime_line *line = context;
    reqtime_class was = reqtime_enter(&line->times->book, REQTIME_STILL);
    int64_t ready = line->inner.sys->wait_fd(line->inner.sys_ctx, descriptor, want_write, timeout_ms);
    reqtime_leave(&line->times->book, was);
    return ready;
}

const plis_sys_t reqtime_line_seam = {
    .socket = line_socket, .reuse_addr = line_reuse_addr, .bind = line_bind, .listen = line_listen,
    .getsockname = line_getsockname, .accept = line_accept, .recv = line_recv, .send = line_send, .close = line_close,
    .wait_readable = line_wait_readable, .wait_fd = line_wait_fd,
};

reqtime_line *reqtime_listen(reqtime *times, plis_t *listener, timerow_kind kind) {
    reqtime_line *line;
    plis_seam seam = {.sys = &reqtime_line_seam};
    if (listener == NULL || times->line_count >= REQTIME_LINES) return NULL;
    line = &times->lines[times->line_count];
    seam.sys_ctx = line;
    if (!plis_through(listener, &seam, &line->inner)) return NULL;
    line->times = times;
    line->listener = listener;
    line->kind = kind;
    times->line_count++;
    return line;
}

void reqtime_unlisten(reqtime *times) {
    for (uint32_t index = 0; index < times->line_count; index++) {
        plis_seam ours;
        (void)plis_through(times->lines[index].listener, &times->lines[index].inner, &ours);
    }
    times->line_count = 0;
}

static reqtime_conn *conn_at(reqtime_line *line, uint32_t handle) {
    return line == NULL ? NULL : conn_of(line, plis_descriptor(line->listener, handle));
}

void reqtime_begun(reqtime_line *line, uint32_t handle, const reqtime_mark *begun) {
    reqtime_conn *conn = conn_at(line, handle);
    if (conn != NULL && !conn->answered && begun->at_us > conn->whole.at_us) conn->begun = *begun;
}

void reqtime_named(reqtime_line *line, uint32_t handle, core_str_t name) {
    reqtime_conn *conn = conn_at(line, handle);
    if (conn != NULL && name.len > 0) timerow_name(&conn->named, name);
}
