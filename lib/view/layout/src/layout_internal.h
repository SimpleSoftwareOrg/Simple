#ifndef LIB_VIEW_LAYOUT_SRC_LAYOUT_INTERNAL_H
#define LIB_VIEW_LAYOUT_SRC_LAYOUT_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/layout/layout.h"

bool layout_is_name(core_str_t word);
bool layout_number(core_str_t word, uint32_t *number);
uint32_t layout_groups(const layout *tree);
uint32_t layout_tabs(const layout *tree, uint32_t group);
uint32_t layout_parts(const layout *tree, uint32_t split);
uint32_t layout_sum(const layout *tree, uint32_t split);
layout_rc layout_check(const layout *tree);

#endif
