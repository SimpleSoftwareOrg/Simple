#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/layout/src/layout_internal.h"

uint32_t layout_portion(uint32_t share, uint32_t part, uint32_t whole) {
    uint32_t portion = share * part / whole;
    return portion == 0 ? 1 : portion;
}

static void settle(layout *tree, uint32_t split) {
    uint32_t largest = split + 1;
    for (uint32_t node = split + 1; node < tree->node_count; node++) {
        if (tree->nodes[node].parent == split && tree->nodes[node].share > tree->nodes[largest].share) largest = node;
    }
    tree->nodes[largest].share = core_at_most_u16(tree->nodes[largest].share + LAYOUT_WHOLE - layout_sum(tree, split), LAYOUT_WHOLE);
}

static void drop_group(layout *tree, uint32_t group) {
    uint32_t split = tree->nodes[group].parent;
    uint32_t sum;
    layout_drop_node(tree, group);
    sum = layout_sum(tree, split);
    for (uint32_t node = split + 1; node < tree->node_count; node++) {
        if (tree->nodes[node].parent == split) {
            tree->nodes[node].share = core_at_most_u16(layout_portion(tree->nodes[node].share, LAYOUT_WHOLE, sum), LAYOUT_WHOLE);
        }
    }
    settle(tree, split);
}

static void drop_side(layout *tree, uint32_t root) {
    memset(&tree->sides[layout_area_of(tree, root)], 0, sizeof tree->sides[0]);
    layout_drop_node(tree, root);
}

static void drop_split(layout *tree, uint32_t split) {
    layout_node *part = &tree->nodes[split + 1];
    part->share = tree->nodes[split].share;
    part->parent = tree->nodes[split].parent;
    layout_drop_node(tree, split);
}

static void join(layout *tree, uint32_t split) {
    uint32_t share = tree->nodes[split].share;
    uint8_t outer = tree->nodes[split].parent;
    for (uint32_t node = split + 1; node < tree->node_count; node++) {
        layout_node *part = &tree->nodes[node];
        if (part->parent != split) continue;
        part->share = core_at_most_u16(layout_portion(part->share, share, LAYOUT_WHOLE), LAYOUT_WHOLE);
        part->parent = outer;
    }
    layout_drop_node(tree, split);
    settle(tree, outer);
}

static bool mend(layout *tree, uint32_t node) {
    const layout_node *own = &tree->nodes[node];
    if (!layout_is_split(tree, node)) {
        if (layout_tabs(tree, node) > 0) return false;
        if (layout_is_root(tree, node)) drop_side(tree, node);
        else drop_group(tree, node);
        return true;
    }
    if (layout_parts(tree, node) == 1) {
        drop_split(tree, node);
        return true;
    }
    if (layout_is_root(tree, node) || tree->nodes[own->parent].kind != own->kind) return false;
    join(tree, node);
    return true;
}

void layout_tidy(layout *tree) {
    uint32_t node = 0;
    while (node < tree->node_count) node = mend(tree, node) ? 0 : node + 1;
}
