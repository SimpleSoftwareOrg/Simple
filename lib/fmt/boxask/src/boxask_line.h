#ifndef LIB_FMT_BOXASK_SRC_BOXASK_LINE_H
#define LIB_FMT_BOXASK_SRC_BOXASK_LINE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/boxask/boxask.h"

typedef struct boxask_range {
    const char *mark;
    uint64_t least;
    uint64_t most;
} boxask_range;

extern const boxask_range boxask_ranges[BOXASK_NUMBERS];

__attribute__((warn_unused_result)) bool boxask_line(core_str_t *rest, const char *mark, core_str_t *value);
__attribute__((warn_unused_result)) bool boxask_line_is(core_str_t *rest, const char *line);
void boxask_halves(core_str_t value, core_str_t *first, core_str_t *second);
__attribute__((warn_unused_result)) bool boxask_number_read(core_str_t text, uint64_t *number);
__attribute__((warn_unused_result)) bool boxask_numbers_read(core_str_t *rest, uint64_t numbers[BOXASK_NUMBERS]);

#endif
