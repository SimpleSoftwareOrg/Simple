#ifndef LIB_RT_EVCAT_TESTS_MODEL_ROWS_H
#define LIB_RT_EVCAT_TESTS_MODEL_ROWS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evcat/evcat.h"

typedef struct model_row {
    uint32_t offset;
    uint32_t bytes;
    uint32_t count;
    int64_t low;
    int64_t high;
} model_row;

typedef struct model_part {
    const char *entry;
    const ev_field *fields;
    uint16_t field_count;
    const model_row *rows;
    size_t row_count;
} model_part;

__attribute__((warn_unused_result)) bool model_rows_equal(const model_part *part);

#endif
