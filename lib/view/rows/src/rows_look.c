#include <stddef.h>
#include <string.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

enum { ROWS_NOT_YET_BYTES = 1 };

bool rows_looked(uint64_t conn) {
    return conn >> ROWS_LOOK_BIT == ROWS_LOOK_MARK;
}

static bool rows_look_run(const rows_reply *reply, rows *builder) {
    rows_page page;
    if (!rows_page_open(&page, reply->table)) return false;
    rows_page_start(&page, reply->start);
    builder->data = true;
    builder->page = &page;
    reply->fill_data(builder, reply->subject);
    rows_page_close(builder, 0);
    builder->page = NULL;
    return !builder->overflow;
}

uint32_t rows_look_prepare(const rows_reply *reply, call_reply *fixed) {
    rows counter = {.capacity = ROWS_TAIL_MAX, .counting = true};
    if (reply->is_error != 0) {
        fixed->overflow = 0;
        return 0;
    }
    if (reply->fill_data == NULL) {
        fixed->is_error = 1;
        fixed->overflow = 0;
        fixed->bytes = ROWS_NOT_YET_BYTES;
        return fixed->bytes;
    }
    if (!rows_look_run(reply, &counter)) return 0;
    fixed->overflow = 0;
    fixed->rows = counter.rows;
    fixed->bytes = counter.used;
    return fixed->bytes;
}

static bool rows_look_fill(const rows_reply *reply, unsigned char *tail, uint32_t bytes) {
    rows writer = {.bytes = tail, .capacity = bytes};
    if (reply->is_error != 0 || reply->fill_data == NULL || bytes > ROWS_TAIL_MAX) return false;
    return rows_look_run(reply, &writer) && writer.used == bytes;
}

void rows_fill_asked(const rows_reply *reply, const call_reply *fixed, unsigned char *tail) {
    if (fixed == NULL || tail == NULL || fixed->bytes == 0) return;
    if (!rows_looked(fixed->conn)) {
        rows_fill_text(reply, tail, fixed->bytes);
        return;
    }
    if (reply == NULL || !rows_look_fill(reply, tail, fixed->bytes)) memset(tail, 0, fixed->bytes);
}

const char *rows_look_why(const call_reply *fixed) {
    if (fixed == NULL || !rows_looked(fixed->conn) || fixed->is_error == 0) return NULL;
    return fixed->bytes == ROWS_NOT_YET_BYTES ? "not on a page yet" : NULL;
}
