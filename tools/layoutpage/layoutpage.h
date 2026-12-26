#ifndef TOOLS_LAYOUTPAGE_LAYOUTPAGE_H
#define TOOLS_LAYOUTPAGE_LAYOUTPAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/a2uiwire/a2uiwire.h"
#include "lib/view/a2ui/a2ui.h"
#include "lib/view/layouthistory/layouthistory.h"
#include "lib/view/panels/panels.h"

enum {
    LAYOUTPAGE_PROPS_MAX = 2048,
    LAYOUTPAGE_DATA_MAX = 64,
    LAYOUTPAGE_TEXT_MAX = 131072,
    LAYOUTPAGE_ARENA_BYTES = 262144,
    LAYOUTPAGE_LINE_MAX = A2UI_MAX_INBOUND_LINE,
    LAYOUTPAGE_ANSWER_MAX = 262144
};

typedef enum { LAYOUTPAGE_SHOWN = 0, LAYOUTPAGE_REFUSED, LAYOUTPAGE_NO_ACTION, LAYOUTPAGE_BROKEN } layoutpage_rc;

typedef struct layoutpage_store {
    a2ui_view_comp_t components[PANELS_COMPONENTS_MAX];
    a2ui_view_prop_t props[LAYOUTPAGE_PROPS_MAX];
    a2ui_view_data_t data[LAYOUTPAGE_DATA_MAX];
    char text[LAYOUTPAGE_TEXT_MAX];
} layoutpage_store;

typedef struct layoutpage {
    layoutpage_store stores[2];
    a2ui_view_surface_t surfaces[2];
    a2ui_view_scratch_t scratch;
    a2ui_scratch_t reading;
    a2ui_in_event_t event;
    panels_room room;
    panels_known known;
    layouthistory history;
    layouthistory_room changing;
    unsigned char arena[LAYOUTPAGE_ARENA_BYTES];
    uint32_t present;
    uint8_t reserved[4];
} layoutpage;

layoutpage_rc layoutpage_begin(layoutpage *page, core_buf_t *answer);
layoutpage_rc layoutpage_line(layoutpage *page, core_str_t line, core_buf_t *answer);

extern const panels_row layoutpage_rows[];
extern const uint32_t layoutpage_row_count;

#endif
