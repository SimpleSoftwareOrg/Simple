#ifndef TOOLS_LAKE_USAGE_COLLECT_USAGE_COLLECT_H
#define TOOLS_LAKE_USAGE_COLLECT_USAGE_COLLECT_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/ports/ports.h"
#include "tools/lake/usage/lines/usage_lines.h"
#include "tools/lake/usage/list/usage_list.h"
#include "tools/lake/usage/marks/usage_marks.h"
#include "tools/lake/usage/read/usage_read.h"
#include "tools/lake/usage/seen/usage_seen.h"

typedef enum {
    USAGE_COLLECT_OK = 0,
    USAGE_COLLECT_USAGE = 1,
    USAGE_COLLECT_LIST = 2,
    USAGE_COLLECT_DAMAGED = 3,
    USAGE_COLLECT_SOURCE = 4,
    USAGE_COLLECT_FULL = 5,
    USAGE_COLLECT_OUTPUT = 6
} usage_collect_rc;

typedef enum { USAGE_ANSWERS = 0, USAGE_REFUSALS, USAGE_TABLES } usage_table;

typedef struct usage_block {
    char *bytes;
    size_t capacity;
    core_buf_t rows;
} usage_block;

typedef struct usage_counts {
    uint64_t files;
    uint64_t unreadable;
    uint64_t unchanged;
    uint64_t marks_ignored;
    uint64_t lines;
    uint64_t answers;
    uint64_t repeats;
    uint64_t different;
    uint64_t odd;
    uint64_t malformed;
    uint64_t too_long;
    uint64_t refused;
} usage_counts;

typedef struct usage_collect {
    ports_kfs_t state;
    usage_files sources;
    usage_seen seen;
    char *window;
    size_t window_bytes;
    usage_block tables[USAGE_TABLES];
    usage_marks marks;
    usage_block marks_old;
    usage_block marks_new;
    usage_counts counts;
    usage_reading reading;
} usage_collect;

const usage_list_kinds *usage_collect_kinds(void);
usage_collect_rc usage_collect_run(usage_collect *collect, const usage_list *list);

#endif
