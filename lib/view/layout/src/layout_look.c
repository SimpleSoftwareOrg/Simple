#include "lib/base/core/narrow.h"
#include "lib/view/layout/src/layout_internal.h"

static layout_rc change_group(layout *tree, uint32_t group, layout_kind kind) {
    if (tree->nodes[group].kind == kind) return LAYOUT_OK;
    if (layout_area_of(tree, group) != LAYOUT_CENTRE) return LAYOUT_INSIDE;
    tree->nodes[group].kind = core_at_most_u8(kind, LAYOUT_TILES);
    tree->nodes[group].open = 0;
    for (uint32_t index = 0; index < tree->panel_count; index++) {
        if (tree->panels[index].group == group) tree->panels[index].columns = kind == LAYOUT_TILES ? 1 : 0;
    }
    return LAYOUT_OK;
}

static layout_rc set_phone(layout *tree, const layout_wish *wish, uint32_t panel) {
    uint32_t count = 0;
    layout_forget(tree, panel);
    if (wish->out) return LAYOUT_OK;
    for (uint32_t index = 0; index < tree->panel_count; index++) count += tree->panels[index].phone > 0 ? 1u : 0u;
    if (wish->number > count) return LAYOUT_PLACE;
    for (uint32_t index = 0; index < tree->panel_count; index++) tree->panels[index].phone += tree->panels[index].phone > wish->number ? 1 : 0;
    tree->panels[panel].phone = core_at_most_u8(wish->number + 1u, LAYOUT_PANELS_MAX);
    return LAYOUT_OK;
}

layout_rc layout_change_look(layout *tree, const layout_wish *wish, uint32_t panel) {
    uint32_t group = tree->panels[panel].group;
    bool is_tile = tree->nodes[group].kind == LAYOUT_TILES;
    if (wish->verb == LAYOUT_SET_PHONE) return set_phone(tree, wish, panel);
    if (wish->verb == LAYOUT_TO_TILES) return change_group(tree, group, LAYOUT_TILES);
    if (wish->verb == LAYOUT_TO_TABS) return change_group(tree, group, LAYOUT_GROUP);
    if (wish->verb == LAYOUT_OPEN) {
        uint8_t open_tab = 0;
        if (!is_tile) {
            if (!core_narrow_u8(panel - layout_first(tree, group), &open_tab) || open_tab >= LAYOUT_TABS_MAX) return LAYOUT_TABS;
            tree->nodes[group].open = open_tab;
        }
        return LAYOUT_OK;
    }
    if (!is_tile) return LAYOUT_NO_TILE;
    tree->panels[panel].columns = core_at_most_u8(wish->number, LAYOUT_COLUMNS_MAX);
    return LAYOUT_OK;
}
