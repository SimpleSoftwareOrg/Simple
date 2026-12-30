#ifndef LIB_DS_CHECKFIGURES_CHECKFIGURES_H
#define LIB_DS_CHECKFIGURES_CHECKFIGURES_H

#include <stdint.h>

enum { CHECKFIGURES_ROWS_MOST = 65535, CHECKFIGURES_CERTAIN = 1000000, CHECKFIGURES_NOT_KNOWN = 0 };

typedef struct checkfigures_row {
    uint64_t check;
    uint64_t version;
    uint64_t processor_ms;
    uint64_t wait_ms;
    uint32_t corner;
    uint32_t runs;
    uint32_t reds;
    uint32_t catches;
    uint32_t false_alarms;
    uint32_t unsteady;
    uint32_t left_out;
    uint32_t first_day;
    uint32_t last_day;
    uint32_t misses;
    uint32_t back_runs;
    uint32_t wait_timed;
    uint32_t cpu_timed;
    uint32_t series;
    uint32_t first_link;
    uint32_t next_link;
} checkfigures_row;

_Static_assert(sizeof(checkfigures_row) == 96, "a row is 96 bytes without a gap");

typedef struct checkfigures_totals {
    uint64_t check;
    uint64_t version;
    uint64_t processor_ms;
    uint64_t wait_ms;
    uint32_t corner;
    uint32_t runs;
    uint32_t reds;
    uint32_t catches;
    uint32_t false_alarms;
    uint32_t unsteady;
    uint32_t left_out;
    uint32_t first_day;
    uint32_t last_day;
    uint32_t wait_timed;
    uint32_t cpu_timed;
    uint32_t series;
} checkfigures_totals;

typedef enum {
    CHECKFIGURES_APPLIED = 0,
    CHECKFIGURES_NEW_VERSION,
    CHECKFIGURES_REPEATED,
    CHECKFIGURES_INCOMPLETE,
    CHECKFIGURES_SMALLER,
    CHECKFIGURES_FULL,
    CHECKFIGURES_NO_SUCH_ROW,
    CHECKFIGURES_OLD_SERIES
} checkfigures_rc;

__attribute__((warn_unused_result)) checkfigures_rc checkfigures_put(checkfigures_row *rows, uint32_t capacity, const checkfigures_totals *totals);
__attribute__((warn_unused_result)) checkfigures_rc checkfigures_miss(checkfigures_row *rows, uint32_t capacity, uint64_t check, uint32_t corner);
__attribute__((warn_unused_result)) checkfigures_rc checkfigures_back(checkfigures_row *rows, uint32_t capacity, uint64_t check, uint32_t corner);
__attribute__((warn_unused_result)) checkfigures_rc checkfigures_leave(checkfigures_row *rows, uint32_t capacity, uint64_t check);
__attribute__((warn_unused_result)) const checkfigures_row *checkfigures_find(const checkfigures_row *rows, uint32_t capacity, uint64_t check, uint32_t corner);
__attribute__((warn_unused_result)) uint32_t checkfigures_count(const checkfigures_row *rows, uint32_t capacity);
__attribute__((warn_unused_result)) uint32_t checkfigures_most(const checkfigures_row *row);

#endif
