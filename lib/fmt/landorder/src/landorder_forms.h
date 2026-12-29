#ifndef LIB_FMT_LANDORDER_SRC_LANDORDER_FORMS_H
#define LIB_FMT_LANDORDER_SRC_LANDORDER_FORMS_H

#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/landorder/landorder.h"

typedef enum {
    LANDORDER_AS_NAME = 0,
    LANDORDER_AS_TEXT,
    LANDORDER_AS_HEX,
    LANDORDER_AS_WORD,
    LANDORDER_AS_NUMBER,
    LANDORDER_AS_LARGE,
    LANDORDER_AS_CHANGE,
    LANDORDER_AS_COUNT,
    LANDORDER_AS_BLOCK
} landorder_kind_of_value;

typedef enum { LANDORDER_ONCE = 0, LANDORDER_ROWS, LANDORDER_INSIDE } landorder_repeat;

typedef struct landorder_field {
    const char *mark;
    size_t offset;
    size_t most;
    landorder_kind_of_value kind;
    const char *const *words;
} landorder_field;

typedef struct landorder_part {
    const landorder_field *fields;
    size_t field_count;
    size_t rows_offset;
    size_t count_offset;
    size_t row_bytes;
    landorder_repeat repeat;
} landorder_part;

typedef struct landorder_shape {
    const char *head;
    size_t offset;
    const landorder_part *parts;
    size_t part_count;
} landorder_shape;

__attribute__((warn_unused_result)) const landorder_shape *landorder_shape_of(landorder_form form);

#endif
