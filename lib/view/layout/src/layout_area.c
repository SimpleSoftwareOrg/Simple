#include "lib/view/layout/src/layout_internal.h"

bool layout_is_split(const layout *tree, uint32_t node) {
    return tree->nodes[node].kind == LAYOUT_ROW || tree->nodes[node].kind == LAYOUT_COLUMN;
}

bool layout_is_root(const layout *tree, uint32_t node) {
    return tree->nodes[node].parent == node;
}

static uint32_t root_of(const layout *tree, uint32_t node) {
    while (!layout_is_root(tree, node)) node = tree->nodes[node].parent;
    return node;
}

uint32_t layout_centre(const layout *tree) {
    return root_of(tree, tree->node_count - 1u);
}

uint32_t layout_area_of(const layout *tree, uint32_t node) {
    uint32_t root = root_of(tree, node);
    uint32_t before = 0;
    uint32_t area = 0;
    for (uint32_t index = 0; index < root; index++) before += layout_is_root(tree, index) ? 1u : 0u;
    while (area < LAYOUT_CENTRE && (tree->sides[area].size == 0 || before > 0)) {
        before -= tree->sides[area].size == 0 ? 0u : 1u;
        area++;
    }
    return area;
}

bool layout_centre_is_empty(const layout *tree) {
    return tree->panel_count == 0 || tree->panels[tree->panel_count - 1].group < layout_centre(tree);
}
