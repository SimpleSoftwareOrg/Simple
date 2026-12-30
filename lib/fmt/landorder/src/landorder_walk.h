#ifndef LIB_FMT_LANDORDER_SRC_LANDORDER_WALK_H
#define LIB_FMT_LANDORDER_SRC_LANDORDER_WALK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/landorder/src/landorder_forms.h"

typedef struct landorder_walk landorder_walk;

struct landorder_walk {
    const landorder_shape *shape;
    const char *record;
    char *fill;
    const landorder_field *row_fields;
    size_t row_base;
    size_t row_field_count;
    core_str_t rest;
    core_buf_t *into;
    uint32_t number;
    size_t part;
    uint32_t outer_row;
    uint32_t outer_count;
    uint32_t inner_row;
    uint32_t inner_count;
    size_t outer_base;
    size_t field;
    bool in_inside;
    bool started;
};

void landorder_walk_start(landorder_walk *walk);
__attribute__((warn_unused_result)) bool landorder_walk_step(landorder_walk *walk, const landorder_field **field, size_t *offset);
__attribute__((warn_unused_result)) static inline bool landorder_walk_next(landorder_walk *walk, const landorder_field **field, size_t *offset) {
    if (walk->field < walk->row_field_count) {
        *field = &walk->row_fields[walk->field];
        *offset = walk->row_base + (*field)->offset;
        walk->field++;
        return true;
    }
    return landorder_walk_step(walk, field, offset);
}
__attribute__((warn_unused_result)) landorder_fault landorder_check_text(const landorder_field *field, core_str_t text);

#endif
