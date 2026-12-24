#include "lib/view/layout/src/layout_internal.h"

static const char *const words[] = {[LAYOUT_GROUP] = "tabs(", [LAYOUT_ROW] = "row(", [LAYOUT_COLUMN] = "column("};

static void close_before(const layout *tree, uint32_t node, core_buf_t *text) {
    uint32_t before = node - 1u;
    if (tree->nodes[before].kind != LAYOUT_GROUP) return;
    for (; tree->nodes[before].parent != tree->nodes[node].parent; before = tree->nodes[before].parent) core_buf_put_char(text, ')');
    core_buf_put_char(text, ',');
}

static void write_group(const layout *tree, uint32_t group, core_buf_t *text) {
    uint32_t tab = 0;
    for (uint32_t index = 0; index < tree->panel_count; index++) {
        if (tree->panels[index].group != group) continue;
        if (tab > 0) core_buf_put_char(text, ',');
        core_buf_put_str(text, core_str_from_cstr(tree->panels[index].name));
        if (tab > 0 && tab == tree->nodes[group].open) core_buf_put_char(text, '*');
        tab++;
    }
    core_buf_put_char(text, ')');
}

bool layout_write(const layout *tree, core_buf_t *text) {
    if (tree->node_count == 0) return false;
    for (uint32_t node = 0; node < tree->node_count; node++) {
        if (node > 0) {
            close_before(tree, node, text);
            core_buf_put_u64(text, tree->nodes[node].share);
            core_buf_put_char(text, ':');
        }
        core_buf_put_str(text, core_str_from_cstr(words[tree->nodes[node].kind]));
        if (tree->nodes[node].kind == LAYOUT_GROUP) write_group(tree, node, text);
    }
    for (uint32_t node = tree->node_count - 1u; node > 0; node = tree->nodes[node].parent) core_buf_put_char(text, ')');
    return !core_buf_overflow(text);
}
