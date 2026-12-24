#include <string.h>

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

static layout_rc read_panel(layout_reader *reader, uint8_t group, uint8_t tab) {
    layout *tree = reader->tree;
    core_str_t name = take_until(reader, ",)*");
    if (!layout_is_name(name)) return LAYOUT_NAME;
    if (tab == LAYOUT_TABS_MAX) return LAYOUT_TABS;
    if (tree->panel_count == LAYOUT_PANELS_MAX) return LAYOUT_PANELS;
    memcpy(tree->panels[tree->panel_count].name, name.ptr, name.len);
    tree->panels[tree->panel_count].group = group;
    tree->panel_count++;
    if (!take(reader, "*")) return LAYOUT_OK;
    if (tab == 0 || tree->nodes[group].open != 0) return LAYOUT_STAR;
    tree->nodes[group].open = tab;
    return LAYOUT_OK;
}

static layout_rc read_group(layout_reader *reader, uint16_t share) {
    layout *tree = reader->tree;
    uint8_t group = tree->node_count;
    uint8_t tab = 0;
    if (layout_groups(tree) == LAYOUT_GROUPS_MAX) return LAYOUT_GROUPS;
    tree->nodes[group] = (layout_node){.share = share, .kind = LAYOUT_GROUP, .parent = reader->split};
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
    tree->nodes[tree->node_count] = (layout_node){.share = share, .kind = kind & UINT8_MAX, .parent = reader->split};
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

static layout_rc read_part(layout_reader *reader) {
    uint32_t share = LAYOUT_WHOLE;
    layout_rc fault;
    if (reader->open_splits > 0) {
        if (!layout_number(take_until(reader, ":"), &share) || share == 0 || share >= LAYOUT_WHOLE) return LAYOUT_SHARE;
        if (!take(reader, ":")) return LAYOUT_SHARE;
    }
    if (take(reader, "row(")) return open_split(reader, share & UINT16_MAX, LAYOUT_ROW);
    if (take(reader, "column(")) return open_split(reader, share & UINT16_MAX, LAYOUT_COLUMN);
    if (!take(reader, "tabs(")) return LAYOUT_WORD;
    fault = read_group(reader, share & UINT16_MAX);
    return fault == LAYOUT_OK ? close_splits(reader) : fault;
}

layout_rc layout_read(layout *tree, core_str_t text) {
    layout_reader reader = {.tree = tree, .rest = text};
    layout_rc fault = text.len > LAYOUT_TEXT_MAX ? LAYOUT_LONG : LAYOUT_OK;
    memset(tree, 0, sizeof *tree);
    while (fault == LAYOUT_OK && (tree->node_count == 0 || reader.open_splits > 0)) fault = read_part(&reader);
    if (fault == LAYOUT_OK && reader.rest.len > 0) fault = LAYOUT_END;
    if (fault == LAYOUT_OK) fault = layout_check(tree);
    if (fault != LAYOUT_OK) memset(tree, 0, sizeof *tree);
    return fault;
}
