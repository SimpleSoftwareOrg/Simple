#ifndef LIB_VIEW_LAYOUT_SRC_LAYOUT_INTERNAL_H
#define LIB_VIEW_LAYOUT_SRC_LAYOUT_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/layout/layout.h"

typedef enum {
    LAYOUT_MOVE = 0,
    LAYOUT_ADD,
    LAYOUT_CLOSE,
    LAYOUT_RESIZE,
    LAYOUT_SET_SIDE,
    LAYOUT_SET_TILE,
    LAYOUT_TO_TILES,
    LAYOUT_TO_TABS,
    LAYOUT_OPEN,
    LAYOUT_SET_PHONE
} layout_verb;

typedef enum { LAYOUT_NO_FOLD = 0, LAYOUT_FOLD, LAYOUT_UNFOLD } layout_fold;

typedef enum { LAYOUT_ANYWHERE = 0, LAYOUT_INTO, LAYOUT_LEFT, LAYOUT_RIGHT, LAYOUT_TOP, LAYOUT_BOTTOM, LAYOUT_ON_SIDE } layout_where;

typedef struct layout_wish {
    core_str_t panel;
    core_str_t target;
    layout_panel moved;
    uint32_t verb;
    uint32_t side;
    uint32_t number;
    uint32_t share;
    uint32_t area;
    uint32_t fold;
    bool whole;
    bool out;
    uint8_t reserved[6];
} layout_wish;

__attribute__((warn_unused_result)) bool layout_is_name(core_str_t word);
__attribute__((warn_unused_result)) bool layout_number(core_str_t word, uint32_t *number);
__attribute__((warn_unused_result)) bool layout_is_split(const layout *tree, uint32_t node);
__attribute__((warn_unused_result)) bool layout_is_root(const layout *tree, uint32_t node);
__attribute__((warn_unused_result)) uint32_t layout_centre(const layout *tree);
__attribute__((warn_unused_result)) uint32_t layout_area_of(const layout *tree, uint32_t node);
__attribute__((warn_unused_result)) bool layout_centre_is_empty(const layout *tree);
__attribute__((warn_unused_result)) uint32_t layout_groups(const layout *tree);
__attribute__((warn_unused_result)) uint32_t layout_tabs(const layout *tree, uint32_t group);
__attribute__((warn_unused_result)) uint32_t layout_parts(const layout *tree, uint32_t split);
__attribute__((warn_unused_result)) uint32_t layout_sum(const layout *tree, uint32_t split);
__attribute__((warn_unused_result)) layout_rc layout_check(const layout *tree);
__attribute__((warn_unused_result)) uint32_t layout_length(const layout *tree);
__attribute__((warn_unused_result)) layout_rc layout_words(core_str_t change, layout_wish *wish);
__attribute__((warn_unused_result)) uint32_t layout_find(const layout *tree, core_str_t name);
__attribute__((warn_unused_result)) uint32_t layout_first(const layout *tree, uint32_t group);
void layout_take_out(layout *tree, uint32_t panel);
void layout_forget(layout *tree, uint32_t panel);
void layout_put_in(layout *tree, uint32_t group, uint32_t tab, const layout_panel *panel);
void layout_drop_node(layout *tree, uint32_t node);
__attribute__((warn_unused_result)) uint32_t layout_split(layout *tree, uint32_t node, uint32_t side);
__attribute__((warn_unused_result)) uint32_t layout_portion(uint32_t share, uint32_t part, uint32_t whole);
void layout_new_area(layout *tree, uint32_t node);
void layout_tidy(layout *tree);
__attribute__((warn_unused_result)) layout_rc layout_put_on_side(layout *tree, const layout_wish *wish);
__attribute__((warn_unused_result)) layout_rc layout_change_side(layout *tree, const layout_wish *wish);
__attribute__((warn_unused_result)) layout_rc layout_change_look(layout *tree, const layout_wish *wish, uint32_t panel);

#endif
