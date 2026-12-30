#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/panels/tests/panels_kit.h"

enum { STEP_BYTES = 6, NAMES = 8, LAYOUTS = 8 };

static const char *const names[NAMES] = {"runs", "runs_tab", "cost", "alarms", "p04", "p05", "p06", "p23"};
static const char *const layouts[LAYOUTS] = {
    "tabs(runs)",
    "row(500:tabs(runs,cost*),500:tabs(alarms,runs_tab))",
    "tabs(gone,p04,p05)",
    "row(400:tabs(p06,p07,p08),600:column(500:tabs(p09,p10,p11),500:tabs(p12,p13,p14)))",
    "tabs(p15,p16,p17,p18,p19,p20,p21,p22)",
    "tabs(p23",
    "left(280:tabs(runs,gone));bottom(-220:tabs(p04));row(500:tabs(cost,alarms*),500:tiles(2:p05,1:p06));phone(p06,gone)",
    "right(320:column(500:tabs(p07),500:tabs(p08,p09)));tiles(1:runs,4:runs_tab,2:p23)",
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void check_page(void) {
    const a2ui_view_surface_t *surface = kit_surface();
    require(surface->comp_count <= PANELS_COMPONENTS_MAX);
    require(kit_known()->count > 0 && kit_known()->count <= PANELS_TABS_MAX);
    require(kit_can_be_sent_anew());
    for (size_t index = 1; index < surface->comp_count; index++) {
        require(!core_str_eq(surface->mem.comps[index].comp_id, surface->mem.comps[index - 1].comp_id));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char own[LAYOUT_TEXT_MAX + 1];
    size_t length = size < sizeof own ? size : sizeof own - 1;
    panels_kit_begin();
    for (size_t start = 0; start + STEP_BYTES <= size && start < STEP_BYTES * 8; start += STEP_BYTES) {
        const char *name = names[data[start] % NAMES];
        *kit_size_of(name) = (kit_size){.components = 1 + data[start + 1] * 2u, .drawn = data[start + 2] * 2u,
                                         .signs = data[start + 4] * 2u, .values = data[start + 5] % 64u, .value_signs = data[start + 5] / 64u * 21800u};
        panels_kit_row(name)->scrolls = data[start + 3] % 2 == 0;
        require(kit_show(layouts[data[start + 3] / 2 % LAYOUTS]) == A2UI_VIEW_OK);
        check_page();
    }
    if (length > 0) memcpy(own, data, length);
    own[length] = '\0';
    require(kit_show(own) == A2UI_VIEW_OK);
    check_page();
    return 0;
}
