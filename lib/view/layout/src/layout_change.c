#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/layout/src/layout_internal.h"

enum { SHARE_LEAST = 50, SHARE_MOST = 950 };

static layout_rc add_at_end(layout *tree, const layout_panel *moved) {
    uint32_t centre = layout_centre(tree);
    for (uint32_t step = 0; step < tree->node_count; step++) {
        uint32_t node = (centre + step) % tree->node_count;
        uint32_t tabs = layout_tabs(tree, node);
        if (layout_is_split(tree, node) || tabs == LAYOUT_TABS_MAX) continue;
        layout_put_in(tree, node, tabs, moved);
        return LAYOUT_OK;
    }
    return LAYOUT_TABS;
}

static layout_rc put_into(layout *tree, const layout_wish *wish, uint32_t target) {
    uint32_t group = tree->panels[target].group;
    uint32_t tabs;
    if (wish->verb == LAYOUT_MOVE) layout_take_out(tree, layout_find(tree, wish->panel));
    tabs = layout_tabs(tree, group);
    if (tabs == LAYOUT_TABS_MAX) return LAYOUT_TABS;
    if (wish->number > tabs) return LAYOUT_PLACE;
    layout_put_in(tree, group, wish->number, &wish->moved);
    if (layout_centre_is_empty(tree)) return LAYOUT_LAST;
    layout_tidy(tree);
    return LAYOUT_OK;
}

static bool is_all_of(const layout *tree, uint32_t panel, const layout_wish *wish, uint32_t target) {
    if (wish->whole) return tree->panels[panel].group == layout_centre(tree) && layout_tabs(tree, layout_centre(tree)) == 1;
    return panel == target && layout_tabs(tree, tree->panels[panel].group) == 1;
}

static uint32_t neighbour_of(const layout *tree, uint32_t panel) {
    return layout_first(tree, tree->panels[panel].group) == panel ? panel + 1 : panel - 1;
}

static layout_rc put_beside(layout *tree, const layout_wish *wish, uint32_t target) {
    uint32_t panel = layout_find(tree, wish->panel);
    uint32_t group;
    if (wish->verb == LAYOUT_MOVE) {
        if (is_all_of(tree, panel, wish, target)) return LAYOUT_OK;
        if (panel == target) target = neighbour_of(tree, panel);
        if (target > panel) target--;
        layout_take_out(tree, panel);
        if (layout_centre_is_empty(tree)) return LAYOUT_LAST;
        layout_tidy(tree);
    }
    if (layout_groups(tree) == LAYOUT_GROUPS_MAX) return LAYOUT_GROUPS;
    group = layout_split(tree, wish->whole ? layout_centre(tree) : tree->panels[target].group, wish->side);
    layout_put_in(tree, group, 0, &wish->moved);
    layout_tidy(tree);
    return layout_check(tree);
}

static layout_rc close_panel(layout *tree, uint32_t panel) {
    layout_forget(tree, panel);
    layout_take_out(tree, panel);
    if (layout_centre_is_empty(tree)) return LAYOUT_LAST;
    layout_tidy(tree);
    return LAYOUT_OK;
}

static uint32_t find_bar(const layout *tree, uint32_t bar) {
    uint32_t count = 0;
    for (uint32_t node = 1; node < tree->node_count; node++) {
        count += layout_is_root(tree, node) || tree->nodes[node].parent == node - 1 ? 0u : 1u;
        if (count == bar) return node;
    }
    return 0;
}

static layout_rc move_bar(layout *tree, const layout_wish *wish) {
    uint32_t after = wish->number == 0 ? 0 : find_bar(tree, wish->number);
    uint32_t before = after - 1u;
    uint32_t share = wish->share < SHARE_LEAST ? (uint32_t)SHARE_LEAST : wish->share;
    uint32_t both;
    if (after == 0) return LAYOUT_BAR;
    while (tree->nodes[before].parent != tree->nodes[after].parent) before = tree->nodes[before].parent;
    both = (uint32_t)tree->nodes[before].share + tree->nodes[after].share;
    share = layout_portion(both, share > SHARE_MOST ? (uint32_t)SHARE_MOST : share, LAYOUT_WHOLE);
    tree->nodes[before].share = core_at_most_u16(share, LAYOUT_WHOLE);
    tree->nodes[after].share = core_at_most_u16(both - share, LAYOUT_WHOLE);
    return LAYOUT_OK;
}

static layout_rc put_panel(layout *tree, const layout_wish *wish) {
    uint32_t target = layout_find(tree, wish->target);
    if (wish->side == LAYOUT_ON_SIDE) return layout_put_on_side(tree, wish);
    if (wish->side == LAYOUT_ANYWHERE) return add_at_end(tree, &wish->moved);
    if (!wish->whole && target == tree->panel_count) return LAYOUT_UNKNOWN;
    return wish->side == LAYOUT_INTO ? put_into(tree, wish, target) : put_beside(tree, wish, target);
}

static layout_rc change_panel(layout *tree, layout_wish *wish) {
    uint32_t panel = layout_find(tree, wish->panel);
    bool stands = panel < tree->panel_count;
    if (wish->verb == LAYOUT_ADD) {
        if (stands) return LAYOUT_THERE;
        memcpy(wish->moved.name, wish->panel.ptr, wish->panel.len);
        return tree->panel_count == LAYOUT_PANELS_MAX ? LAYOUT_PANELS : put_panel(tree, wish);
    }
    if (!stands) return LAYOUT_UNKNOWN;
    wish->moved = tree->panels[panel];
    if (wish->verb == LAYOUT_CLOSE) return close_panel(tree, panel);
    return wish->verb == LAYOUT_MOVE ? put_panel(tree, wish) : layout_change_look(tree, wish, panel);
}

static layout_rc change_tree(layout *tree, layout_wish *wish) {
    if (wish->verb == LAYOUT_RESIZE) return move_bar(tree, wish);
    return wish->verb == LAYOUT_SET_SIDE ? layout_change_side(tree, wish) : change_panel(tree, wish);
}

layout_rc layout_change(layout *tree, core_str_t change, layout *spare) {
    layout_wish wish;
    layout_rc fault = tree->node_count == 0 ? LAYOUT_EMPTY : layout_words(change, &wish);
    if (fault != LAYOUT_OK) return fault;
    *spare = *tree;
    fault = change_tree(spare, &wish);
    if (fault == LAYOUT_OK && layout_length(spare) > LAYOUT_TEXT_MAX) return LAYOUT_LONG;
    if (fault == LAYOUT_OK) *tree = *spare;
    return fault;
}
