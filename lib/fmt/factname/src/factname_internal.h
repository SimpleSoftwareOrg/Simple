#ifndef LIB_FMT_FACTNAME_SRC_FACTNAME_INTERNAL_H
#define LIB_FMT_FACTNAME_SRC_FACTNAME_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/fmt/factname/factname.h"

typedef struct factname_row {
    const char *mark;
    uint64_t least;
    uint64_t most;
    uint32_t base;
} factname_row;

typedef struct factname_values {
    uint64_t part[FACTNAME_PARTS];
    factname_line line;
} factname_values;

extern const factname_row factname_rows[FACTNAME_PARTS];

__attribute__((warn_unused_result)) bool factname_sound(const factname_values *values, factname_part last);
__attribute__((warn_unused_result)) factname_values factname_event_values(const factname_event *event);
__attribute__((warn_unused_result)) factname_values factname_run_values(const factname_run *run);

#endif
