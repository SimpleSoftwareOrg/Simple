#include "lib/base/core/narrow.h"
#include "lib/io/reqtime/src/reqtime_internal.h"

static bool conn_waits(const reqtime_conn *conn) {
    const bool whole = conn->answered && conn->wanted > 0 && conn->bytes_out >= conn->wanted;
    return conn->used && conn->bytes_in > 0 && !whole;
}

static bool line_free(const reqtime_line *line) {
    for (uint32_t place = 0; place < REQTIME_CONNS; place++) {
        if (conn_waits(&line->conns[place])) return false;
    }
    return true;
}

bool reqtime_nobody_waits(const reqtime *times) {
    for (uint32_t index = 0; index < times->line_count; index++) {
        if (!line_free(&times->lines[index])) return false;
    }
    return true;
}

static int64_t next_number(reqtime *times) {
    int64_t now = posix_clock_utc_us(times->book.clock);
    if (now <= 0) return 0;
    if (now <= times->numbered) now = times->numbered + 1;
    times->numbered = now;
    return now;
}

static reqtime_conn *conn_of(reqtime_line *line, uint32_t place) {
    return line != NULL && place < REQTIME_CONNS && line->conns[place].used ? &line->conns[place] : NULL;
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

void reqtime_taken(reqtime_line *line, uint32_t conn, core_str_t bytes) {
    reqtime_conn *asked = conn_of(line, conn);
    if (asked == NULL || asked->answered) return;
    if (asked->bytes_in == 0) asked->number = next_number(line->times);
    asked->whole = reqtime_look(&line->times->book);
    asked->begun = asked->whole;
    asked->bytes_in = plus_bytes(asked->bytes_in, bytes.len);
    take_lead(asked, bytes.ptr, bytes.len);
    if (line->kind == TIMEROW_PAGE) reqtime_ahead_add(asked, bytes);
}

static void note_last(reqtime_conn *conn, const reqtime_mark *now) {
    conn->last_us = now->at_us;
    conn->last_still_us = now->spent_us[REQTIME_STILL];
}

void reqtime_sending(reqtime_line *line, uint32_t conn, core_str_t bytes) {
    reqtime_conn *asked = conn_of(line, conn);
    if (asked == NULL) return;
    if (!asked->answered) {
        asked->first = reqtime_look(&line->times->book);
        note_last(asked, &asked->first);
        reqtime_answer_head(asked, bytes);
    }
    asked->answered = true;
    if (line->kind == TIMEROW_CALL) reqtime_tool_ends(asked, bytes);
}

void reqtime_sent(reqtime_line *line, uint32_t conn, core_str_t bytes) {
    reqtime_conn *asked = conn_of(line, conn);
    reqtime_mark now;
    if (asked == NULL) return;
    asked->bytes_out = plus_bytes(asked->bytes_out, bytes.len);
    if (line->kind == TIMEROW_CALL) {
        reqtime_tail_add(&asked->tail, bytes);
        reqtime_say_add(&asked->say, bytes);
    }
    now = reqtime_look(&line->times->book);
    note_last(asked, &now);
}

static timerow_end ended(const reqtime_conn *conn) {
    if (!conn->answered || conn->bytes_out == 0) return TIMEROW_UNANSWERED;
    if (conn->wanted == 0) return TIMEROW_UNKNOWN;
    return conn->bytes_out >= conn->wanted ? TIMEROW_WHOLE : TIMEROW_CUT;
}

static void never_answered(reqtime *times, reqtime_conn *conn) {
    conn->first = reqtime_look(&times->book);
    note_last(conn, &conn->first);
}

static void conn_ends(reqtime_line *line, reqtime_conn *conn) {
    reqtime *times = line->times;
    timerow row = conn->named;
    if (!conn->answered) never_answered(times, conn);
    row.kind = (line->kind == TIMEROW_PAGE ? reqtime_conn_kind(conn) : line->kind) & UINT8_MAX;
    row.ended = ended(conn) & UINT8_MAX;
    row.status = conn->status;
    row.failed = conn->failed ? 1 : 0;
    row.bytes_in = conn->bytes_in;
    row.bytes_out = conn->bytes_out;
    row.whole_us = reqtime_between(conn->whole.at_us, conn->last_us);
    row.wait_us = reqtime_between(conn->whole.at_us, conn->begun.at_us);
    row.reader_us = reqtime_between(conn->first.spent_us[REQTIME_STILL], conn->last_still_us);
    row.send_us = reqtime_between(conn->first.at_us + row.reader_us, conn->last_us);
    row.longest_us = conn->unseen_us;
    reqtime_spread(&row, &conn->begun, &conn->first);
    row.began_us = conn->number;
    reqtime_put(&times->store, &row, TIMEROW_LAYOUT);
}

void reqtime_closing(reqtime_line *line, uint32_t conn) {
    reqtime_conn *asked = conn_of(line, conn);
    if (asked == NULL) return;
    if (asked->bytes_in > 0) conn_ends(line, asked);
    asked->used = false;
}

void reqtime_nobody(reqtime_line *line) {
    if (line != NULL) line->looked_us = reqtime_look(&line->times->book).at_us;
}

void reqtime_accepted(reqtime_line *line, uint32_t conn) {
    uint64_t now;
    if (line == NULL || conn >= REQTIME_CONNS) return;
    now = reqtime_look(&line->times->book).at_us;
    line->conns[conn] = (reqtime_conn){.used = true, .unseen_us = line->looked_us == 0 ? 0 : reqtime_between(line->looked_us, now)};
}

void reqtime_waiting(reqtime_line *line) {
    if (line != NULL) line->was = reqtime_enter(&line->times->book, REQTIME_STILL);
}

void reqtime_waited(reqtime_line *line) {
    if (line == NULL) return;
    reqtime_leave(&line->times->book, line->was);
    line->looked_us = line->times->book.sums.at_us;
}

reqtime_line *reqtime_listen(reqtime *times, timerow_kind kind) {
    reqtime_line *line;
    if (times->line_count >= REQTIME_LINES) return NULL;
    line = &times->lines[times->line_count];
    line->times = times;
    line->kind = kind;
    times->line_count++;
    return line;
}

void reqtime_begun(reqtime_line *line, uint32_t conn, const reqtime_mark *begun) {
    reqtime_conn *asked = conn_of(line, conn);
    if (asked != NULL && !asked->answered && begun->at_us > asked->whole.at_us) asked->begun = *begun;
}

void reqtime_begins(reqtime_line *line, uint32_t conn) {
    reqtime_conn *asked = conn_of(line, conn);
    if (asked != NULL && !asked->answered) asked->begun = reqtime_look(&line->times->book);
}

void reqtime_named(reqtime_line *line, uint32_t conn, core_str_t name) {
    reqtime_conn *asked = conn_of(line, conn);
    if (asked != NULL && name.len > 0) timerow_name(&asked->named, name);
}

int64_t reqtime_number(const reqtime_line *line, uint32_t conn) {
    return line != NULL && conn < REQTIME_CONNS && line->conns[conn].used ? line->conns[conn].number : 0;
}

void reqtime_tap(reqtime_line *line, const timetap *tap) {
    timerow row = timetap_row(tap);
    int64_t now;
    if (line == NULL) return;
    now = posix_clock_utc_us(line->times->book.clock);
    row.began_us = now > 0 ? now : 0;
    if (reqtime_tap_has_room(line->times, row.began_us)) {
        reqtime_put(&line->times->store, &row, TIMEROW_LAYOUT_TAP);
    } else {
        reqtime_lose(&line->times->store, 1);
    }
}
