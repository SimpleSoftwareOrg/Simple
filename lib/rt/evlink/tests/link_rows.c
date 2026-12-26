#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evlink/tests/link_rows.h"
#include "lib/rt/rawfile/rawfile.h"

enum { ROW_BYTES = 40, ROW_COUNT_AT = 4, ROW_HEAD_AT = 8, ROW_STEP = 8, ENTRIES_BEFORE = 2 };

static bool row_of(uint16_t entries, unsigned char *row) {
    uint32_t count = entries;
    memset(row, 0, ROW_BYTES);
    memcpy(row + ROW_COUNT_AT, &count, sizeof count);
    return evcat_head(&ev_rt_catalog, entries, row + ROW_HEAD_AT);
}

uint32_t link_rows_before(unsigned char *body, uint32_t size) {
    unsigned char now[ROW_BYTES];
    unsigned char before[ROW_BYTES];
    uint32_t changed = 0;
    if (!row_of(ev_rt_catalog.entry_count, now) || !row_of(ENTRIES_BEFORE, before)) return 0;
    for (uint32_t row = 0; row + ROW_BYTES <= size; row += ROW_STEP) {
        if (memcmp(body + row, now, ROW_BYTES) != 0) continue;
        memcpy(body + row, before, ROW_BYTES);
        changed++;
    }
    return changed;
}

bool link_rows_file_before(unsigned char *file, uint32_t size) {
    rawfile_record record;
    uint32_t offset = RAWFILE_HEADER_BYTES;
    while (offset < size) {
        if (!rawfile_parse(file + offset, size - offset, offset, &record)) return false;
        if (record.type == RAWFILE_OPEN && link_rows_before(file + offset, record.size) > 0) {
            if (!rawfile_seal(file + offset, record.size)) return false;
        }
        offset += record.size;
    }
    return true;
}
