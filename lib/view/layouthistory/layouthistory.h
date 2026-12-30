#ifndef LIB_VIEW_LAYOUTHISTORY_LAYOUTHISTORY_H
#define LIB_VIEW_LAYOUTHISTORY_LAYOUTHISTORY_H

#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/layout/layout.h"

enum { LAYOUTHISTORY_STEPS_MAX = 15, LAYOUTHISTORY_TEXT_ROOM = LAYOUT_TEXT_MAX + 4 };

typedef struct layouthistory {
    uint32_t revision;
    uint32_t steps;
    char texts[LAYOUTHISTORY_STEPS_MAX + 1][LAYOUTHISTORY_TEXT_ROOM];
    char standard[LAYOUTHISTORY_TEXT_ROOM];
} layouthistory;

typedef struct layouthistory_wish {
    core_str_t change;
    uint32_t base;
    uint8_t reserved[4];
} layouthistory_wish;

typedef struct layouthistory_room {
    layout tree;
    layout spare;
    char text[LAYOUTHISTORY_TEXT_ROOM];
} layouthistory_room;

_Static_assert(sizeof(layouthistory_room) == 1748, "the room for a change is 1,748 bytes");

__attribute__((warn_unused_result)) layout_rc layouthistory_begin(layouthistory *history, core_str_t standard, layouthistory_room *room);
__attribute__((warn_unused_result)) core_str_t layouthistory_text(const layouthistory *history);
__attribute__((warn_unused_result)) layout_rc layouthistory_change(layouthistory *history, const layouthistory_wish *wish, layouthistory_room *room);
__attribute__((warn_unused_result)) layout_rc layouthistory_put(layouthistory *history, const layout *tree, uint32_t base, layouthistory_room *room);

#endif
