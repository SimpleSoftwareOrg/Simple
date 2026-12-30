#include "lib/base/core/narrow.h"
#include "lib/drv/reqtime/src/reqtime_internal.h"

static reqtime_conn *conn_of(reqtime_line *line, uint32_t handle) {
    return line != NULL && handle < PLIS_ROOM_CONN && line->conns[handle].used ? &line->conns[handle] : NULL;
}

static void conn_open(reqtime_line *line, uint32_t handle, uint32_t unseen_us) {
    if (handle < PLIS_ROOM_CONN) line->conns[handle] = (reqtime_conn){.used = true, .unseen_us = unseen_us};
}

static uint32_t plus_bytes(uint32_t bytes, uint64_t more) {
    return core_at_most_u32(bytes + more, UINT32_MAX);
}

static void take_lead(reqtime_conn *conn, const char *bytes, size_t len) {
    for (size_t index = 0; index < len && conn->lead_bytes < REQTIME_LEAD_BYTES; index++) {
        conn->lead[conn->lead_bytes] = bytes[index];
        conn->lead_bytes++;
    }
}

static void conn_took(reqtime_line *line, reqtime_conn *conn, core_str_t bytes) {
    if (conn->answered) return;
    conn->whole = reqtime_look(&line->times->book);
    conn->begun = conn->whole;
    conn->bytes_in = plus_bytes(conn->bytes_in, bytes.len);
    take_lead(conn, bytes.ptr, bytes.len);
}

static void conn_answers(reqtime_line *line, uint32_t handle, core_str_t bytes) {
    reqtime_conn *conn = &line->conns[handle];
    if (!conn->answered) {
        conn->first = reqtime_look(&line->times->book);
        conn->last_us = conn->first.at_us;
        reqtime_answer_head(conn, bytes);
        if (line->namer.name != NULL) line->namer.name(line->namer.context, handle, conn->status);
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

static void conn_sent(reqtime_line *line, reqtime_conn *conn, size_t len) {
    conn->bytes_out = plus_bytes(conn->bytes_out, len);
    conn->last_us = reqtime_look(&line->times->book).at_us;
}

static void conn_told(reqtime_line *line, const plis_told *told) {
    reqtime_conn *conn = conn_of(line, told->conn);
    if (conn == NULL) return;
    if (told->kind == PLIS_TOLD_TAKEN) conn_took(line, conn, (core_str_t){told->bytes, told->len});
    if (told->kind == PLIS_TOLD_SENDING) conn_answers(line, told->conn, (core_str_t){told->bytes, told->len});
    if (told->kind == PLIS_TOLD_SENT) conn_sent(line, conn, told->len);
    if (told->kind != PLIS_TOLD_CLOSING) return;
    if (conn->bytes_in > 0) conn_ends(line, conn);
    conn->used = false;
}

static void line_accepted(reqtime_line *line, uint32_t handle) {
    uint64_t now = reqtime_look(&line->times->book).at_us;
    conn_open(line, handle, line->looked_us == 0 ? 0 : reqtime_between(line->looked_us, now));
}

static void line_told(void *context, const plis_told *told) {
    reqtime_line *line = context;
    reqtime_book *book = &line->times->book;
    switch (told->kind) {
    case PLIS_TOLD_NOBODY: line->looked_us = reqtime_look(book).at_us; return;
    case PLIS_TOLD_ACCEPTED: line_accepted(line, told->conn); return;
    case PLIS_TOLD_WAITING: line->was = reqtime_enter(book, REQTIME_STILL); return;
    case PLIS_TOLD_WAITED:
        reqtime_leave(book, line->was);
        line->looked_us = book->sums.at_us;
        return;
    case PLIS_TOLD_TAKEN:
    case PLIS_TOLD_SENDING:
    case PLIS_TOLD_SENT:
    case PLIS_TOLD_CLOSING: conn_told(line, told); return;
    default: return;
    }
}

reqtime_line *reqtime_listen(reqtime *times, plis_t *listener, timerow_kind kind) {
    reqtime_line *line;
    plis_watch watch = {.told = line_told};
    if (listener == NULL || times->line_count >= REQTIME_LINES) return NULL;
    line = &times->lines[times->line_count];
    watch.context = line;
    if (!plis_tell(listener, &watch)) return NULL;
    line->times = times;
    line->listener = listener;
    line->kind = kind;
    times->line_count++;
    return line;
}

void reqtime_ask_name(reqtime_line *line, const reqtime_namer *namer) {
    if (line != NULL) line->namer = *namer;
}

void reqtime_unlisten(reqtime *times) {
    for (uint32_t index = 0; index < times->line_count; index++) (void)plis_tell(times->lines[index].listener, NULL);
    times->line_count = 0;
}

void reqtime_begun(reqtime_line *line, uint32_t handle, const reqtime_mark *begun) {
    reqtime_conn *conn = conn_of(line, handle);
    if (conn != NULL && !conn->answered && begun->at_us > conn->whole.at_us) conn->begun = *begun;
}

void reqtime_named(reqtime_line *line, uint32_t handle, core_str_t name) {
    reqtime_conn *conn = conn_of(line, handle);
    if (conn != NULL && name.len > 0) timerow_name(&conn->named, name);
}
