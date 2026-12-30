#ifndef LIB_VIEW_LAYOUTWORDS_LAYOUTWORDS_H
#define LIB_VIEW_LAYOUTWORDS_LAYOUTWORDS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/layout/layout.h"
#include "lib/view/layouthistory/layouthistory.h"
#include "lib/view/panels/panels.h"

enum {
    LAYOUTWORDS_LINES_MAX = 8,
    LAYOUTWORDS_NOTED = 3,
    LAYOUTWORDS_MOVED_MAX = LAYOUT_PANELS_MAX + LAYOUTWORDS_LINES_MAX,
    LAYOUTWORDS_SHOW_ROOM = 5120,
    LAYOUTWORDS_ANSWER_ROOM = 12288
};

typedef enum {
    LAYOUTWORDS_CHANGED = 0,
    LAYOUTWORDS_SAME,
    LAYOUTWORDS_STANDARD,
    LAYOUTWORDS_NOT_YOURS,
    LAYOUTWORDS_BAD_COUNT,
    LAYOUTWORDS_OLD,
    LAYOUTWORDS_NO_SCREEN,
    LAYOUTWORDS_NO_PANEL,
    LAYOUTWORDS_BAD_LINE
} layoutwords_rc;

typedef enum { LAYOUTWORDS_STANDS = 0, LAYOUTWORDS_CLOSED } layoutwords_what;

typedef struct layoutwords_screen {
    const panels_row *rows;
    layouthistory *history;
    uint32_t row_count;
    uint32_t owner;
    uint32_t person;
    uint8_t reserved[4];
} layoutwords_screen;

typedef struct layoutwords_wish {
    const core_str_t *lines;
    uint32_t line_count;
    uint32_t base;
} layoutwords_wish;

typedef struct layoutwords_room {
    layouthistory_room work;
    layout before;
    layout after;
    uint32_t effective;
} layoutwords_room;

typedef struct layoutwords_moved {
    char name[LAYOUT_NAME_MAX + 1];
    uint8_t area;
    uint8_t what;
} layoutwords_moved;

typedef struct layoutwords_result {
    layoutwords_rc outcome;
    layout_rc reason;
    uint32_t line;
    uint32_t revision;
    uint32_t count;
    bool step;
    uint8_t reserved[3];
    layoutwords_moved moved[LAYOUTWORDS_MOVED_MAX];
} layoutwords_result;

_Static_assert(sizeof(layoutwords_room) == 2856, "the room for a change is 2,856 bytes");
_Static_assert(sizeof(layoutwords_result) == 672, "a result is 672 bytes");

__attribute__((warn_unused_result)) bool layoutwords_show(const layoutwords_screen *screen, layoutwords_room *room, core_buf_t *text);
void layoutwords_change(const layoutwords_screen *screen, const layoutwords_wish *wish, layoutwords_room *room, layoutwords_result *result);
__attribute__((warn_unused_result)) bool layoutwords_answer(const layoutwords_screen *screen, const layoutwords_result *result, const layoutwords_room *room,
                                                            core_buf_t *text);
__attribute__((warn_unused_result)) bool layoutwords_note(const layoutwords_screen *screen, const layoutwords_result *result, core_buf_t *text);
__attribute__((warn_unused_result)) bool layoutwords_mark(core_str_t person, core_buf_t *text);

#endif
