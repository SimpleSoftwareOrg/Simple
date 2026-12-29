#ifndef LIB_VIEW_LAYOUT_LAYOUT_H
#define LIB_VIEW_LAYOUT_LAYOUT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    LAYOUT_TEXT_MAX = 640,
    LAYOUT_CHANGE_MAX = 96,
    LAYOUT_NAME_MAX = 24,
    LAYOUT_PANELS_MAX = 16,
    LAYOUT_GROUPS_MAX = 8,
    LAYOUT_SPLITS_MAX = 7,
    LAYOUT_NODES_MAX = LAYOUT_GROUPS_MAX + LAYOUT_SPLITS_MAX,
    LAYOUT_DEPTH_MAX = 4,
    LAYOUT_TABS_MAX = 8,
    LAYOUT_COLUMNS_MAX = 4,
    LAYOUT_SIDE_LEAST = 160,
    LAYOUT_SIDE_MOST = 960,
    LAYOUT_SIDE_WIDTH = 320,
    LAYOUT_SIDE_HEIGHT = 220,
    LAYOUT_WHOLE = 1000
};

typedef enum {
    LAYOUT_OK = 0,
    LAYOUT_LONG,
    LAYOUT_WORD,
    LAYOUT_END,
    LAYOUT_NAME,
    LAYOUT_SHARE,
    LAYOUT_STAR,
    LAYOUT_EMPTY,
    LAYOUT_TWICE,
    LAYOUT_SINGLE,
    LAYOUT_SAME,
    LAYOUT_SUM,
    LAYOUT_PANELS,
    LAYOUT_TABS,
    LAYOUT_GROUPS,
    LAYOUT_SPLITS,
    LAYOUT_DEPTH,
    LAYOUT_UNKNOWN,
    LAYOUT_THERE,
    LAYOUT_LAST,
    LAYOUT_PLACE,
    LAYOUT_BAR,
    LAYOUT_OLD,
    LAYOUT_NO_STEP,
    LAYOUT_SIZE,
    LAYOUT_ORDER,
    LAYOUT_AGAIN,
    LAYOUT_INSIDE,
    LAYOUT_NO_CENTRE,
    LAYOUT_COLUMNS,
    LAYOUT_PHONE,
    LAYOUT_NO_SIDE,
    LAYOUT_NO_TILE
} layout_rc;

typedef enum { LAYOUT_GROUP = 0, LAYOUT_ROW, LAYOUT_COLUMN, LAYOUT_TILES } layout_kind;

typedef enum { LAYOUT_SIDE_LEFT = 0, LAYOUT_SIDE_RIGHT, LAYOUT_SIDE_BOTTOM, LAYOUT_SIDES_MAX, LAYOUT_CENTRE = LAYOUT_SIDES_MAX } layout_area;

typedef struct layout_node {
    uint16_t share;
    uint8_t kind;
    uint8_t parent;
    uint8_t open;
    uint8_t reserved;
} layout_node;

typedef struct layout_panel {
    char name[LAYOUT_NAME_MAX + 1];
    uint8_t group;
    uint8_t columns;
    uint8_t phone;
} layout_panel;

typedef struct layout_side {
    uint16_t size;
    uint8_t folded;
    uint8_t reserved;
} layout_side;

typedef struct layout {
    layout_node nodes[LAYOUT_NODES_MAX];
    layout_panel panels[LAYOUT_PANELS_MAX];
    layout_side sides[LAYOUT_SIDES_MAX];
    uint8_t node_count;
    uint8_t panel_count;
} layout;

_Static_assert(sizeof(layout) == 552, "a layout is 552 bytes");

__attribute__((warn_unused_result)) layout_rc layout_read(layout *tree, core_str_t text);
__attribute__((warn_unused_result)) bool layout_write(const layout *tree, core_buf_t *text);
__attribute__((warn_unused_result)) layout_rc layout_change(layout *tree, core_str_t change, layout *spare);

#endif
