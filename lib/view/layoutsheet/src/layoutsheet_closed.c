#include "lib/view/layoutsheet/src/layoutsheet_internal.h"

static bool is_open(const layout *tree, core_str_t name) {
    for (uint32_t index = 0; index < tree->panel_count; index++) {
        if (core_str_eq(name, core_str_from_cstr(tree->panels[index].name))) return true;
    }
    return false;
}

const layoutsheet_setting *layoutsheet_closed(const layoutsheet *sheet) {
    for (uint32_t index = 0; index < sheet->setting_count; index++) {
        if (!is_open(&sheet->tree, sheet->settings[index].panel)) return &sheet->settings[index];
    }
    return NULL;
}
