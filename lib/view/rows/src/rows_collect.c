#include <stddef.h>

#include "lib/view/rows/rows.h"

bool rows_collect(const rows_reply *reply, unsigned char *place, uint32_t capacity, uint32_t *bytes) {
    rows writer = {.bytes = place, .data = true};
    if (bytes == NULL) return false;
    *bytes = 0;
    if (reply == NULL || reply->fill == NULL || place == NULL) return false;
    writer.capacity = capacity < ROWS_TAIL_MAX ? capacity : ROWS_TAIL_MAX;
    reply->fill(&writer, reply->subject);
    if (writer.overflow) return false;
    *bytes = writer.used;
    return true;
}
