#ifndef LIB_VIEW_VIEWERSCREENS_SRC_VIEWERSCREENS_INTERNAL_H
#define LIB_VIEW_VIEWERSCREENS_SRC_VIEWERSCREENS_INTERNAL_H

#include "lib/view/viewerscreens/viewerscreens.h"

__attribute__((warn_unused_result)) a2ui_view_surface_t *viewerscreens_surface_at(
    const viewerscreens *screens,
    uint32_t slot,
    uint32_t index,
    bool want_now);

#endif
