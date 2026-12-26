#include <stddef.h>

#include "lib/view/screenblock/src/screenblock_internal.h"

bool screenblock_join_run(const screenblock_drawn *drawn, const screenblock_joining *joining, rows_data *joined) {
    const uint64_t conn = (uint64_t)ROWS_LOOK_MARK << ROWS_LOOK_BIT;
    call_reply fixed = {0};
    if (drawn == NULL || joining == NULL || joined == NULL || drawn->join == NULL) return false;
    const rows_reply reply = {.subject = joining, .fill_data = drawn->join, .table = drawn->joined, .start = joining->start};
    uint32_t bytes = rows_prepare(&reply, conn, &fixed);
    if (fixed.overflow != 0 || joining->place == NULL || bytes > joining->capacity) return false;
    rows_fill_asked(&reply, &fixed, joining->place);
    return rows_data_open(joined, joining->place, bytes, drawn->joined);
}
