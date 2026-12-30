#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/layout/src/layout_internal.h"

typedef struct layout_reader {
    layout *tree;
    core_str_t rest;
    uint8_t split;
    uint8_t open_splits;
    uint8_t reserved[6];
} layout_reader;

static bool take(layout_reader *reader, const char *word) {
    core_str_t wanted = core_str_from_cstr(word);
    if (!core_str_starts_with(reader->rest, wanted)) return false;
    reader->rest.ptr += wanted.len;
    reader->rest.len -= wanted.len;
    return true;
}

static core_str_t take_until(layout_reader *reader, const char *ends) {
    core_str_t word = {reader->rest.ptr, 0};
    while (word.len < reader->rest.len && memchr(ends, word.ptr[word.len], strlen(ends)) == NULL) word.len++;
    reader->rest.ptr += word.len;
    reader->rest.len -= word.len;
    return word;
}

static layout_rc read_columns(layout_reader *reader, layout_panel *panel) {
    uint32_t columns = 0;
    if (!layout_number(take_until(reader, ":,)"), &columns) || columns == 0 || columns > LAYOUT_COLUMNS_MAX) return LAYOUT_COLUMNS;
    panel->columns = core_at_most_u8(columns, LAYOUT_COLUMNS_MAX);
    return take(reader, ":") ? LAYOUT_OK : LAYOUT_COLUMNS;
}

static layout_rc read_name(layout_reader *reader, layout_panel *panel) {
    core_str_t name = take_until(reader, ",)*");
    if (!layout_is_name(name)) return LAYOUT_NAME;
    memcpy(panel->name, name.ptr, name.len);
    return LAYOUT_OK;
}

static layout_rc read_panel(layout_reader *reader, uint8_t group, uint8_t tab) {
    layout *tree = reader->tree;
    layout_panel panel = {.group = group};
    bool is_tile = tree->nodes[group].kind == LAYOUT_TILES;
    layout_rc fault = is_tile ? read_columns(reader, &panel) : LAYOUT_OK;
    if (fault == LAYOUT_OK) fault = read_name(reader, &panel);
    if (fault != LAYOUT_OK) return fault;
    if (tab == LAYOUT_TABS_MAX) return LAYOUT_TABS;
    if (tree->panel_count == LAYOUT_PANELS_MAX) return LAYOUT_PANELS;
    tree->panels[tree->panel_count] = panel;
    tree->panel_count++;
    if (!take(reader, "*")) return LAYOUT_OK;
    if (is_tile || tab == 0 || tree->nodes[group].open != 0) return LAYOUT_STAR;
    tree->nodes[group].open = tab;
    return LAYOUT_OK;
}

static layout_rc read_group(layout_reader *reader, uint16_t share, layout_kind kind) {
    layout *tree = reader->tree;
    uint8_t group = tree->node_count;
    uint8_t tab = 0;
    if (layout_groups(tree) == LAYOUT_GROUPS_MAX) return LAYOUT_GROUPS;
    tree->nodes[group] = (layout_node){.share = share, .kind = core_at_most_u8(kind, LAYOUT_TILES), .parent = reader->split};
    tree->node_count++;
    if (take(reader, ")")) return LAYOUT_EMPTY;
    do {
        layout_rc fault = read_panel(reader, group, tab);
        if (fault != LAYOUT_OK) return fault;
        tab++;
    } while (take(reader, ","));
    return take(reader, ")") ? LAYOUT_OK : LAYOUT_WORD;
}

static layout_rc open_split(layout_reader *reader, uint16_t share, layout_kind kind) {
    layout *tree = reader->tree;
    if (tree->node_count - layout_groups(tree) == LAYOUT_SPLITS_MAX) return LAYOUT_SPLITS;
    tree->nodes[tree->node_count] = (layout_node){.share = share, .kind = core_at_most_u8(kind, LAYOUT_TILES), .parent = reader->split};
    reader->split = tree->node_count;
    tree->node_count++;
    reader->open_splits++;
    return LAYOUT_OK;
}

static layout_rc close_splits(layout_reader *reader) {
    while (reader->open_splits > 0 && take(reader, ")")) {
        reader->split = reader->tree->nodes[reader->split].parent;
        reader->open_splits--;
    }
    return reader->open_splits == 0 || take(reader, ",") ? LAYOUT_OK : LAYOUT_WORD;
}

static bool read_share(layout_reader *reader, uint32_t *share) {
    if (reader->open_splits == 0) return true;
    return layout_number(take_until(reader, ":"), share) && *share > 0 && *share < LAYOUT_WHOLE && take(reader, ":");
}

static layout_rc read_part(layout_reader *reader) {
    uint32_t share = LAYOUT_WHOLE;
    layout_rc fault;
    if (!read_share(reader, &share)) return LAYOUT_SHARE;
    if (take(reader, "row(")) return open_split(reader, core_at_most_u16(share, LAYOUT_WHOLE), LAYOUT_ROW);
    if (take(reader, "column(")) return open_split(reader, core_at_most_u16(share, LAYOUT_WHOLE), LAYOUT_COLUMN);
    if (take(reader, "tabs(")) fault = read_group(reader, core_at_most_u16(share, LAYOUT_WHOLE), LAYOUT_GROUP);
    else if (take(reader, "tiles(")) fault = read_group(reader, core_at_most_u16(share, LAYOUT_WHOLE), LAYOUT_TILES);
    else return LAYOUT_WORD;
    return fault == LAYOUT_OK ? close_splits(reader) : fault;
}

static layout_rc read_tree(layout_reader *reader) {
    layout_rc fault;
    reader->split = reader->tree->node_count;
    do fault = read_part(reader);
    while (fault == LAYOUT_OK && reader->open_splits > 0);
    return fault;
}

static uint32_t take_side(layout_reader *reader) {
    static const char *const words[] = {[LAYOUT_SIDE_LEFT] = "left(", [LAYOUT_SIDE_RIGHT] = "right(", [LAYOUT_SIDE_BOTTOM] = "bottom("};
    uint32_t side = 0;
    while (side < LAYOUT_SIDES_MAX && !take(reader, words[side])) side++;
    return side;
}

static layout_rc read_side(layout_reader *reader, layout_side *side) {
    uint32_t size = 0;
    layout_rc fault;
    side->folded = take(reader, "-") ? 1 : 0;
    if (!layout_number(take_until(reader, ":"), &size) || size < LAYOUT_SIDE_LEAST || size > LAYOUT_SIDE_MOST) return LAYOUT_SIZE;
    if (!take(reader, ":")) return LAYOUT_SIZE;
    side->size = core_at_most_u16(size, LAYOUT_SIDE_MOST);
    fault = read_tree(reader);
    if (fault != LAYOUT_OK) return fault;
    if (!take(reader, ")")) return LAYOUT_WORD;
    return take(reader, ";") && reader->rest.len > 0 ? LAYOUT_OK : LAYOUT_NO_CENTRE;
}

static layout_rc misplaced(const layout *tree, uint32_t side) {
    return tree->sides[side].size > 0 ? LAYOUT_AGAIN : LAYOUT_ORDER;
}

static layout_rc read_sides(layout_reader *reader) {
    uint32_t least = 0;
    for (uint32_t side = take_side(reader); side < LAYOUT_SIDES_MAX; side = take_side(reader)) {
        layout_rc fault = side < least ? misplaced(reader->tree, side) : read_side(reader, &reader->tree->sides[side]);
        if (fault != LAYOUT_OK) return fault;
        least = side + 1;
    }
    return take(reader, "phone(") ? LAYOUT_ORDER : LAYOUT_OK;
}

static layout_rc read_phone(layout_reader *reader) {
    uint8_t place = 0;
    if (take(reader, ")")) return LAYOUT_EMPTY;
    do {
        core_str_t name = take_until(reader, ",)");
        uint32_t panel = layout_find(reader->tree, name);
        if (!layout_is_name(name)) return LAYOUT_NAME;
        if (panel == reader->tree->panel_count) return LAYOUT_PHONE;
        if (reader->tree->panels[panel].phone > 0) return LAYOUT_TWICE;
        place++;
        reader->tree->panels[panel].phone = place;
    } while (take(reader, ","));
    return take(reader, ")") ? LAYOUT_OK : LAYOUT_WORD;
}

static layout_rc read_after_the_centre(layout_reader *reader) {
    bool has_phone = false;
    while (take(reader, ";")) {
        uint32_t side = take_side(reader);
        layout_rc fault;
        if (side < LAYOUT_SIDES_MAX) return misplaced(reader->tree, side);
        if (!take(reader, "phone(")) return LAYOUT_END;
        if (has_phone) return LAYOUT_AGAIN;
        fault = read_phone(reader);
        if (fault != LAYOUT_OK) return fault;
        has_phone = true;
    }
    return reader->rest.len > 0 ? LAYOUT_END : LAYOUT_OK;
}

layout_rc layout_read(layout *tree, core_str_t text) {
    layout_reader reader = {.tree = tree, .rest = text};
    layout_rc fault = text.len > LAYOUT_TEXT_MAX ? LAYOUT_LONG : LAYOUT_OK;
    memset(tree, 0, sizeof *tree);
    if (fault == LAYOUT_OK) fault = read_sides(&reader);
    if (fault == LAYOUT_OK) fault = read_tree(&reader);
    if (fault == LAYOUT_OK) fault = read_after_the_centre(&reader);
    if (fault == LAYOUT_OK) fault = layout_check(tree);
    if (fault != LAYOUT_OK) memset(tree, 0, sizeof *tree);
    return fault;
}
