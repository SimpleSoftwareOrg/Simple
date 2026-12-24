#include "lib/view/layout/src/layout_internal.h"

static layout_rc make_side(layout *tree, uint32_t side) {
    uint32_t node = 0;
    if (layout_groups(tree) == LAYOUT_GROUPS_MAX) return LAYOUT_GROUPS;
    while (layout_area_of(tree, node) < side) node++;
    layout_new_area(tree, node);
    tree->sides[side].size = side == LAYOUT_SIDE_BOTTOM ? LAYOUT_SIDE_HEIGHT : LAYOUT_SIDE_WIDTH;
    return LAYOUT_OK;
}

static layout_rc put_at_end(layout *tree, const layout_wish *wish) {
    for (uint32_t node = 0; node < tree->node_count; node++) {
        uint32_t tabs = layout_tabs(tree, node);
        if (layout_area_of(tree, node) != wish->area || layout_is_split(tree, node) || tabs == LAYOUT_TABS_MAX) continue;
        layout_put_in(tree, node, tabs, &wish->moved);
        layout_tidy(tree);
        return LAYOUT_OK;
    }
    return LAYOUT_TABS;
}

layout_rc layout_put_on_side(layout *tree, const layout_wish *wish) {
    bool is_missing = tree->sides[wish->area].size == 0;
    layout_rc fault;
    if (wish->verb == LAYOUT_MOVE) {
        layout_take_out(tree, layout_find(tree, wish->panel));
        if (layout_centre_is_empty(tree)) return LAYOUT_LAST;
        if (is_missing) layout_tidy(tree);
    }
    fault = is_missing ? make_side(tree, wish->area) : LAYOUT_OK;
    return fault == LAYOUT_OK ? put_at_end(tree, wish) : fault;
}

layout_rc layout_change_side(layout *tree, const layout_wish *wish) {
    layout_side *side = &tree->sides[wish->area];
    uint32_t size = wish->number < LAYOUT_SIDE_LEAST ? (uint32_t)LAYOUT_SIDE_LEAST : wish->number;
    if (side->size == 0) return LAYOUT_NO_SIDE;
    if (wish->fold == LAYOUT_NO_FOLD) side->size = (size > LAYOUT_SIDE_MOST ? (uint32_t)LAYOUT_SIDE_MOST : size) & UINT16_MAX;
    else side->folded = wish->fold == LAYOUT_FOLD ? 1 : 0;
    return LAYOUT_OK;
}
