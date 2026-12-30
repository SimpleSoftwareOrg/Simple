#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/layout/src/layout_internal.h"

enum { HALF = LAYOUT_WHOLE / 2 };

uint32_t layout_find(const layout *tree, core_str_t name) {
    uint32_t index = 0;
    while (index < tree->panel_count && !core_str_eq(name, core_str_from_cstr(tree->panels[index].name))) index++;
    return index;
}

uint32_t layout_first(const layout *tree, uint32_t group) {
    uint32_t index = 0;
    while (index < tree->panel_count && tree->panels[index].group < group) index++;
    return index;
}

void layout_drop_node(layout *tree, uint32_t node) {
    uint32_t last = --tree->node_count;
    memmove(&tree->nodes[node], &tree->nodes[node + 1], (last - node) * sizeof tree->nodes[0]);
    memset(&tree->nodes[last], 0, sizeof tree->nodes[0]);
    for (uint32_t index = 0; index < last; index++) tree->nodes[index].parent -= tree->nodes[index].parent > node ? 1 : 0;
    for (uint32_t index = 0; index < tree->panel_count; index++) tree->panels[index].group -= tree->panels[index].group > node ? 1 : 0;
}

static void make_room(layout *tree, uint32_t node) {
    memmove(&tree->nodes[node + 1], &tree->nodes[node], (tree->node_count - node) * sizeof tree->nodes[0]);
    tree->node_count++;
    for (uint32_t index = 0; index < tree->node_count; index++) tree->nodes[index].parent += tree->nodes[index].parent >= node ? 1 : 0;
    for (uint32_t index = 0; index < tree->panel_count; index++) tree->panels[index].group += tree->panels[index].group >= node ? 1 : 0;
}

void layout_new_area(layout *tree, uint32_t node) {
    uint8_t parent = 0;
    if (!core_narrow_u8(node, &parent) || parent >= LAYOUT_NODES_MAX) return;
    make_room(tree, node);
    tree->nodes[node] = (layout_node){.share = LAYOUT_WHOLE, .kind = LAYOUT_GROUP, .parent = parent};
}

static uint32_t end_of(const layout *tree, uint32_t node) {
    uint32_t end = node + 1;
    while (end < tree->node_count && !layout_is_root(tree, end) && tree->nodes[end].parent >= node) end++;
    return end;
}

uint32_t layout_split(layout *tree, uint32_t node, uint32_t side) {
    uint32_t kind = side == LAYOUT_LEFT || side == LAYOUT_RIGHT ? (uint32_t)LAYOUT_ROW : (uint32_t)LAYOUT_COLUMN;
    uint8_t parent = 0;
    if (!core_narrow_u8(node, &parent) || parent >= LAYOUT_NODES_MAX) return LAYOUT_NODES_MAX;
    layout_node split = {.share = tree->nodes[node].share, .kind = core_at_most_u8(kind, LAYOUT_TILES),
                         .parent = tree->nodes[node].parent};
    uint32_t fresh = node + 1;
    make_room(tree, node);
    tree->nodes[node] = split;
    tree->nodes[node + 1].share = HALF;
    tree->nodes[node + 1].parent = parent;
    if (side == LAYOUT_RIGHT || side == LAYOUT_BOTTOM) fresh = end_of(tree, node + 1);
    make_room(tree, fresh);
    tree->nodes[fresh] = (layout_node){.share = HALF, .kind = LAYOUT_GROUP, .parent = parent};
    return fresh;
}

void layout_take_out(layout *tree, uint32_t panel) {
    layout_node *group = &tree->nodes[tree->panels[panel].group];
    uint32_t tab = panel - layout_first(tree, tree->panels[panel].group);
    uint32_t last = --tree->panel_count;
    if (tab == group->open) group->open = 0;
    if (tab < group->open) group->open--;
    memmove(&tree->panels[panel], &tree->panels[panel + 1], (last - panel) * sizeof tree->panels[0]);
    memset(&tree->panels[last], 0, sizeof tree->panels[0]);
}

void layout_forget(layout *tree, uint32_t panel) {
    uint8_t place = tree->panels[panel].phone;
    if (place == 0) return;
    for (uint32_t index = 0; index < tree->panel_count; index++) tree->panels[index].phone -= tree->panels[index].phone > place ? 1 : 0;
    tree->panels[panel].phone = 0;
}

void layout_put_in(layout *tree, uint32_t group, uint32_t tab, const layout_panel *moved) {
    uint8_t group_id = 0;
    uint8_t open_tab = 0;
    if (!core_narrow_u8(group, &group_id) || group_id >= LAYOUT_NODES_MAX) return;
    if (!core_narrow_u8(tab, &open_tab) || open_tab >= LAYOUT_TABS_MAX) return;
    uint32_t panel = layout_first(tree, group) + tab;
    memmove(&tree->panels[panel + 1], &tree->panels[panel], (tree->panel_count - panel) * sizeof tree->panels[0]);
    tree->panel_count++;
    tree->panels[panel] = *moved;
    tree->panels[panel].group = group_id;
    if (tree->nodes[group].kind == LAYOUT_TILES) {
        if (moved->columns == 0) tree->panels[panel].columns = 1;
        return;
    }
    tree->panels[panel].columns = 0;
    tree->nodes[group].open = open_tab;
}
