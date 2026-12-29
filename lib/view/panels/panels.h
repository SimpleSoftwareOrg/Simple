#ifndef LIB_VIEW_PANELS_PANELS_H
#define LIB_VIEW_PANELS_PANELS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/a2ui/a2ui.h"
#include "lib/view/layout/layout.h"

enum {
    PANELS_ROWS_MAX = 24,
    PANELS_TABS_MAX = 16,
    PANELS_PARTS_MAX = 440,
    PANELS_COMPONENTS_MAX = 512,
    PANELS_PART_NAME_MAX = 24,
    PANELS_JSON_MAX = 24576,
    PANELS_TEXT_ROOM = LAYOUT_TEXT_MAX + 4
};

_Static_assert(LAYOUT_PANELS_MAX <= PANELS_TABS_MAX, "every panel of a layout has a tab");

typedef struct panels_known {
    uint8_t rows[PANELS_TABS_MAX];
    uint32_t count;
} panels_known;

typedef struct panels_room {
    layout tree;
    layout spare;
    panels_known open;
    panels_known known;
    char text[PANELS_TEXT_ROOM];
    char json[PANELS_JSON_MAX];
} panels_room;

typedef struct panels_pen {
    a2ui_view_surface_t *surface;
    a2ui_view_scratch_t *scratch;
    panels_room *room;
    const char *panel;
    a2ui_view_rc_t fault;
    bool begun;
    bool in_list;
    uint8_t reserved[2];
} panels_pen;

typedef uint32_t (*panels_draw_fn)(panels_pen *pen, const void *context);

typedef struct panels_row {
    const char *name;
    const char *title;
    panels_draw_fn draw;
    uint16_t parts_max;
    bool scrolls;
    uint8_t reserved[5];
} panels_row;

typedef a2ui_view_rc_t (*panels_frame_fn)(const void *context, a2ui_view_surface_t *out, a2ui_view_scratch_t *scratch);

typedef struct panels_frame {
    const char *children;
    panels_frame_fn draw;
    const void *context;
    uint32_t parts;
    uint8_t reserved[4];
} panels_frame;

typedef struct panels_page {
    const panels_row *rows;
    const void *context;
    panels_room *room;
    const panels_frame *frame;
    core_str_t surface_id;
    core_str_t catalog_id;
    core_str_t layout;
    core_str_t standard;
    panels_known known;
    uint32_t row_count;
    uint32_t revision;
    uint8_t reserved[4];
} panels_page;

__attribute__((warn_unused_result)) a2ui_view_rc_t panels_render(const panels_page *page, a2ui_view_surface_t *out, a2ui_view_scratch_t *scratch);
__attribute__((warn_unused_result)) bool panels_can_take(const panels_row *rows, uint32_t row_count, core_str_t change);

void panels_part(panels_pen *pen, const char *part, const char *type);
void panels_prop(panels_pen *pen, const char *key, const char *json);
void panels_text(panels_pen *pen, const char *key, core_str_t text);
void panels_child(panels_pen *pen, const char *part);
void panels_children(panels_pen *pen, const char *parts);
void panels_list(panels_pen *pen, const char *path, const char *part);
void panels_data(panels_pen *pen, const char *path, core_str_t json);

#endif
