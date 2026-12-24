#ifndef LIB_FMT_ROWEDIT_SRC_ROWEDIT_PLAN_H
#define LIB_FMT_ROWEDIT_SRC_ROWEDIT_PLAN_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/fmt/rowedit/rowedit.h"

enum { ROWEDIT_PIECES = 6 };

typedef struct rowedit_plan {
    size_t from;
    size_t to;
    core_str_t piece[ROWEDIT_PIECES];
} rowedit_plan;

core_str_t rowedit_part(core_str_t text, size_t from, size_t to);
bool rowedit_stands_at(core_str_t text, size_t place, core_str_t wanted);
size_t rowedit_back(core_str_t text, size_t from, size_t to);
size_t rowedit_forward(core_str_t text, size_t from);
bool rowedit_element_valid(core_str_t element);
rowedit_answer rowedit_plan_list(core_str_t text, const rowedit_row *row, rowedit_plan *plan);

#endif
