#include <string.h>

#include "lib/view/layout/src/layout_internal.h"

enum { DIGITS_MAX = 4, BASE = 10 };

static bool is_digit(unsigned char sign) {
    return sign >= '0' && sign <= '9';
}

static bool is_letter(unsigned char sign) {
    return sign >= 'a' && sign <= 'z';
}

bool layout_is_name(core_str_t word) {
    if (word.len == 0 || word.len > LAYOUT_NAME_MAX || !is_letter((unsigned char)word.ptr[0])) return false;
    for (size_t index = 1; index < word.len; index++) {
        unsigned char sign = (unsigned char)word.ptr[index];
        if (!is_letter(sign) && !is_digit(sign) && sign != '_') return false;
    }
    return true;
}

bool layout_number(core_str_t word, uint32_t *number) {
    uint32_t value = 0;
    if (word.len == 0 || word.len > DIGITS_MAX || (word.len > 1 && word.ptr[0] == '0')) return false;
    for (size_t index = 0; index < word.len; index++) {
        unsigned char sign = (unsigned char)word.ptr[index];
        if (!is_digit(sign)) return false;
        value = value * BASE + sign - '0';
    }
    *number = value;
    return true;
}

uint32_t layout_groups(const layout *tree) {
    uint32_t count = 0;
    for (uint32_t node = 0; node < tree->node_count; node++) count += layout_is_split(tree, node) ? 0u : 1u;
    return count;
}

uint32_t layout_tabs(const layout *tree, uint32_t group) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < tree->panel_count; index++) count += tree->panels[index].group == group ? 1u : 0u;
    return count;
}

uint32_t layout_parts(const layout *tree, uint32_t split) {
    uint32_t count = 0;
    for (uint32_t node = split + 1; node < tree->node_count; node++) count += tree->nodes[node].parent == split ? 1u : 0u;
    return count;
}

uint32_t layout_sum(const layout *tree, uint32_t split) {
    uint32_t sum = 0;
    for (uint32_t node = split + 1; node < tree->node_count; node++) sum += tree->nodes[node].parent == split ? tree->nodes[node].share : 0u;
    return sum;
}

static uint32_t depth_of(const layout *tree, uint32_t split) {
    uint32_t depth = 1;
    for (uint32_t node = split; !layout_is_root(tree, node); node = tree->nodes[node].parent) depth++;
    return depth;
}

static bool is_deep(const layout *tree) {
    for (uint32_t node = 0; node < tree->node_count; node++) {
        if (layout_is_split(tree, node) && depth_of(tree, node) > LAYOUT_DEPTH_MAX) return true;
    }
    return false;
}

static layout_rc check_split(const layout *tree, uint32_t split) {
    if (layout_parts(tree, split) == 1) return LAYOUT_SINGLE;
    if (!layout_is_root(tree, split) && tree->nodes[tree->nodes[split].parent].kind == tree->nodes[split].kind) return LAYOUT_SAME;
    return layout_sum(tree, split) == LAYOUT_WHOLE ? LAYOUT_OK : LAYOUT_SUM;
}

static bool fits_its_side(const layout *tree, uint32_t node) {
    uint32_t area = layout_area_of(tree, node);
    uint32_t split = area == LAYOUT_SIDE_BOTTOM ? (uint32_t)LAYOUT_ROW : (uint32_t)LAYOUT_COLUMN;
    if (area == LAYOUT_CENTRE || tree->nodes[node].kind == LAYOUT_GROUP) return true;
    return layout_is_root(tree, node) && tree->nodes[node].kind == split;
}

static layout_rc check_node(const layout *tree, uint32_t node) {
    if (!fits_its_side(tree, node)) return LAYOUT_INSIDE;
    return layout_is_split(tree, node) ? check_split(tree, node) : LAYOUT_OK;
}

static bool stands_before(const layout *tree, uint32_t panel) {
    for (uint32_t index = 0; index < panel; index++) {
        if (strcmp(tree->panels[index].name, tree->panels[panel].name) == 0) return true;
    }
    return false;
}

layout_rc layout_check(const layout *tree) {
    for (uint32_t panel = 0; panel < tree->panel_count; panel++) {
        if (stands_before(tree, panel)) return LAYOUT_TWICE;
    }
    for (uint32_t node = 0; node < tree->node_count; node++) {
        layout_rc fault = check_node(tree, node);
        if (fault != LAYOUT_OK) return fault;
    }
    return is_deep(tree) ? LAYOUT_DEPTH : LAYOUT_OK;
}
