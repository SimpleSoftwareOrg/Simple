#include "lib/view/answerbar/src/answerbar_internal.h"

bool answerbar_layout_fits(const layout *tree) {
    for (uint32_t index = 0; index < tree->panel_count; index++) {
        if (core_str_starts_with(core_str_from_cstr(tree->panels[index].name), core_str_from_cstr("answerbar"))) return false;
    }
    return true;
}
