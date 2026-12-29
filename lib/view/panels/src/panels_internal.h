#ifndef LIB_VIEW_PANELS_SRC_PANELS_INTERNAL_H
#define LIB_VIEW_PANELS_SRC_PANELS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/view/panels/panels.h"

enum { PANELS_ID_MAX = 64 };

typedef struct panels_work {
    const panels_page *page;
    panels_room *room;
    a2ui_view_surface_t *out;
    a2ui_view_scratch_t *scratch;
    size_t bytes;
    uint32_t components;
    uint32_t drawn;
    bool crowded;
    uint8_t reserved[7];
} panels_work;

__attribute__((warn_unused_result)) bool panels_has(const panels_known *known, uint32_t row);
__attribute__((warn_unused_result)) bool panels_open(const panels_page *page);
__attribute__((warn_unused_result)) bool panels_learn(panels_room *room);
__attribute__((warn_unused_result)) size_t panels_head(core_str_t surface_id);
__attribute__((warn_unused_result)) size_t panels_bytes(const a2ui_view_surface_t *surface, size_t first);
__attribute__((warn_unused_result)) bool panels_has_long_value(const a2ui_view_surface_t *surface, size_t first);
void panels_wrap(panels_pen *pen);
__attribute__((warn_unused_result)) a2ui_view_rc_t panels_draw_known(panels_work *work);
__attribute__((warn_unused_result)) a2ui_view_rc_t panels_draw_page(panels_work *work);

#endif
