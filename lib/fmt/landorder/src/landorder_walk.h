#ifndef LIB_FMT_LANDORDER_SRC_LANDORDER_WALK_H
#define LIB_FMT_LANDORDER_SRC_LANDORDER_WALK_H

#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/landorder/src/landorder_forms.h"

typedef struct landorder_walk landorder_walk;

struct landorder_walk {
    const landorder_shape *shape;
    const char *record;
    char *fill;
    landorder_fault (*line)(landorder_walk *walk, const landorder_field *field, size_t offset);
    core_str_t rest;
    core_buf_t *into;
    uint32_t number;
};

__attribute__((warn_unused_result)) landorder_fault landorder_walk_lines(landorder_walk *walk);
__attribute__((warn_unused_result)) landorder_fault landorder_check_text(const landorder_field *field, core_str_t text);

#endif
