#ifndef LIB_VIEW_LAYOUT_SRC_LAYOUT_INTERNAL_H
#define LIB_VIEW_LAYOUT_SRC_LAYOUT_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/layout/layout.h"

typedef enum { LAYOUT_MOVE = 0, LAYOUT_ADD, LAYOUT_CLOSE, LAYOUT_RESIZE } layout_verb;

typedef enum { LAYOUT_ANYWHERE = 0, LAYOUT_INTO, LAYOUT_LEFT, LAYOUT_RIGHT, LAYOUT_TOP, LAYOUT_BOTTOM } layout_side;

typedef struct layout_wish {
    core_str_t panel;
    core_str_t target;
    uint32_t verb;
    uint32_t side;
    uint32_t number;
    uint32_t share;
    bool whole;
    uint8_t reserved[7];
} layout_wish;

bool layout_is_name(core_str_t word);
bool layout_number(core_str_t word, uint32_t *number);
uint32_t layout_groups(const layout *tree);
uint32_t layout_tabs(const layout *tree, uint32_t group);
uint32_t layout_parts(const layout *tree, uint32_t split);
uint32_t layout_sum(const layout *tree, uint32_t split);
bool layout_is_deep(const layout *tree);
layout_rc layout_check(const layout *tree);
layout_rc layout_words(core_str_t change, layout_wish *wish);
uint32_t layout_find(const layout *tree, core_str_t name);
uint32_t layout_first(const layout *tree, uint32_t group);
void layout_take_out(layout *tree, uint32_t panel);
void layout_put_in(layout *tree, uint32_t group, uint32_t tab, core_str_t name);
void layout_drop_node(layout *tree, uint32_t node);
uint32_t layout_split(layout *tree, uint32_t node, uint32_t side);
uint32_t layout_portion(uint32_t share, uint32_t part, uint32_t whole);
void layout_tidy(layout *tree);

#endif
