#include "lib/base/core/narrow.h"
#include "lib/view/layout/src/layout_internal.h"

enum { NUMBER_BYTES = 8, SECOND_PHONE_PLACE = 2 };

typedef struct layout_pen {
    core_buf_t *text;
    size_t length;
} layout_pen;

static const char *const words[] = {[LAYOUT_GROUP] = "tabs(", [LAYOUT_ROW] = "row(", [LAYOUT_COLUMN] = "column(", [LAYOUT_TILES] = "tiles("};
static const char *const sides[] = {[LAYOUT_SIDE_LEFT] = "left(", [LAYOUT_SIDE_RIGHT] = "right(", [LAYOUT_SIDE_BOTTOM] = "bottom("};

static void put(layout_pen *pen, const char *word) {
    core_str_t bytes = core_str_from_cstr(word);
    pen->length += bytes.len;
    core_buf_put_str(pen->text, bytes);
}

static void put_number(layout_pen *pen, uint32_t number) {
    char bytes[NUMBER_BYTES];
    core_buf_t digits;
    if (!core_buf_init(&digits, bytes, sizeof bytes)) return;
    core_buf_put_u64(&digits, number);
    core_buf_put_char(&digits, ':');
    put(pen, core_buf_cstr(&digits));
}

static void close_before(const layout *tree, uint32_t node, layout_pen *pen) {
    uint32_t before = node - 1u;
    if (layout_is_split(tree, before)) return;
    for (; tree->nodes[before].parent != tree->nodes[node].parent; before = tree->nodes[before].parent) put(pen, ")");
    put(pen, ",");
}

static void write_group(const layout *tree, uint32_t group, layout_pen *pen) {
    uint32_t tab = 0;
    for (uint32_t index = 0; index < tree->panel_count; index++) {
        if (tree->panels[index].group != group) continue;
        if (tab > 0) put(pen, ",");
        if (tree->nodes[group].kind == LAYOUT_TILES) put_number(pen, tree->panels[index].columns);
        put(pen, tree->panels[index].name);
        if (tab > 0 && tab == tree->nodes[group].open) put(pen, "*");
        tab++;
    }
    put(pen, ")");
}

static uint32_t write_tree(const layout *tree, uint32_t root, layout_pen *pen) {
    uint32_t node = root;
    do {
        if (node > root) {
            close_before(tree, node, pen);
            put_number(pen, tree->nodes[node].share);
        }
        put(pen, words[tree->nodes[node].kind]);
        if (!layout_is_split(tree, node)) write_group(tree, node, pen);
        node++;
    } while (node < tree->node_count && !layout_is_root(tree, node));
    for (uint32_t last = node - 1u; last != root; last = tree->nodes[last].parent) put(pen, ")");
    return node;
}

static uint32_t at_phone_place(const layout *tree, uint32_t place) {
    uint32_t index = 0;
    while (index < tree->panel_count && tree->panels[index].phone != place) index++;
    return index;
}

static void write_phone(const layout *tree, layout_pen *pen) {
    uint32_t panel = at_phone_place(tree, 1);
    if (panel == tree->panel_count) return;
    put(pen, ";phone(");
    for (uint32_t place = SECOND_PHONE_PLACE; panel < tree->panel_count; place++) {
        if (place > SECOND_PHONE_PLACE) put(pen, ",");
        put(pen, tree->panels[panel].name);
        panel = at_phone_place(tree, place);
    }
    put(pen, ")");
}

static void write_layout(const layout *tree, layout_pen *pen) {
    uint32_t node = 0;
    for (uint32_t side = 0; side < LAYOUT_SIDES_MAX; side++) {
        if (tree->sides[side].size == 0) continue;
        put(pen, sides[side]);
        if (tree->sides[side].folded != 0) put(pen, "-");
        put_number(pen, tree->sides[side].size);
        node = write_tree(tree, node, pen);
        put(pen, ");");
    }
    write_tree(tree, node, pen);
    write_phone(tree, pen);
}

bool layout_write(const layout *tree, core_buf_t *text) {
    layout_pen pen = {.text = text};
    if (tree->node_count == 0) return false;
    write_layout(tree, &pen);
    return !core_buf_overflow(text);
}

uint32_t layout_length(const layout *tree) {
    layout_pen pen = {.text = NULL};
    write_layout(tree, &pen);
    return core_at_most_u32(pen.length, UINT32_MAX);
}
