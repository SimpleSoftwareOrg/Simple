#ifndef LIB_FMT_RESULTSAY_RESULTSAY_H
#define LIB_FMT_RESULTSAY_RESULTSAY_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/buildask/buildask.h"
#include "lib/fmt/testrows/testrows.h"

enum {
    RESULTSAY_BYTES = 4096,
    RESULTSAY_LINE_BYTES = 300,
    RESULTSAY_ERRORS = 64
};

typedef enum resultsay_where {
    RESULTSAY_AS_JUDGED = 1,
    RESULTSAY_NOT_ON_LATEST,
    RESULTSAY_BOTH_CHANGED,
    RESULTSAY_RED_BEFORE,
    RESULTSAY_NO_LONGER_COUNTS
} resultsay_where;

typedef struct resultsay_list {
    const testrows_row *rows;
    uint32_t count;
} resultsay_list;

typedef struct resultsay_running {
    core_str_t what;
    uint64_t ends_in_ms;
    bool end_known;
} resultsay_running;

typedef struct resultsay_result {
    buildask_judged judged;
    resultsay_where where;
    uint32_t engine_class;
    uint64_t edit;
    uint64_t edit_now;
    uint64_t version;
    uint64_t latest;
    resultsay_list errors;
    resultsay_list reds;
    resultsay_list greens;
    uint32_t still_red;
    const core_str_t *files;
    uint32_t file_count;
    const resultsay_running *running;
    uint32_t running_count;
    core_str_t not_covered;
} resultsay_result;

__attribute__((warn_unused_result)) bool resultsay_write(core_buf_t *into, const resultsay_result *result);

#endif
