#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/view/layoutwords/src/layoutwords_internal.h"

static const char *const verbs[] = {"move", "add", "close", "tile", "tiles", "tabs", "phone"};

enum { VERBS = sizeof verbs / sizeof verbs[0] };

static uint32_t root_of(const layout *tree, uint32_t node) {
    while (tree->nodes[node].parent != node) node = tree->nodes[node].parent;
    return node;
}

uint32_t layoutwords_area(const layout *tree, uint32_t node) {
    uint32_t root = root_of(tree, node);
    uint32_t before = 0;
    uint32_t area = 0;
    for (uint32_t index = 0; index < root; index++) before += tree->nodes[index].parent == index ? 1u : 0u;
    while (area < LAYOUT_CENTRE && (tree->sides[area].size == 0 || before > 0)) {
        before -= tree->sides[area].size == 0 ? 0u : 1u;
        area++;
    }
    return area;
}

uint32_t layoutwords_find(const layout *tree, const char *name) {
    uint32_t panel = 0;
    while (panel < tree->panel_count && strcmp(tree->panels[panel].name, name) != 0) panel++;
    return panel;
}

static bool names_a_panel(core_str_t verb) {
    uint32_t index = 0;
    while (index < VERBS && !core_str_eq(verb, core_str_from_cstr(verbs[index]))) index++;
    return index < VERBS;
}

static bool is_subject(core_str_t line, const char *name) {
    core_str_t verb;
    core_str_t panel;
    core_str_t rest;
    core_str_halve(line, core_str_from_cstr(" "), &verb, &rest);
    core_str_halve(rest, core_str_from_cstr(" "), &panel, &rest);
    return names_a_panel(verb) && core_str_eq(panel, core_str_from_cstr(name));
}

static bool has_line(const layoutwords_wish *wish, uint32_t effective, const char *name) {
    for (uint32_t index = 0; index < wish->line_count; index++) {
        if ((effective >> index & 1u) != 0 && is_subject(wish->lines[index], name)) return true;
    }
    return false;
}

static bool has_moved(const layoutwords_wish *wish, const layoutwords_room *room, const layout_panel *panel) {
    uint32_t former = layoutwords_find(&room->before, panel->name);
    if (former == room->before.panel_count) return true;
    if (room->before.panels[former].columns != panel->columns) return true;
    return has_line(wish, room->effective, panel->name);
}

static void add_moved(layoutwords_result *result, const layout *tree, uint32_t panel, layoutwords_what what) {
    layoutwords_moved *moved = &result->moved[result->count];
    memcpy(moved->name, tree->panels[panel].name, sizeof moved->name);
    moved->area = core_at_most_u8(layoutwords_area(tree, tree->panels[panel].group), LAYOUT_CENTRE);
    moved->what = core_at_most_u8(what, LAYOUTWORDS_CLOSED);
    result->count++;
}

void layoutwords_find_moved(const layoutwords_wish *wish, const layoutwords_room *room, layoutwords_result *result) {
    const layout *before = &room->before;
    const layout *after = &room->after;
    for (uint32_t panel = 0; panel < after->panel_count; panel++) {
        if (has_moved(wish, room, &after->panels[panel])) add_moved(result, after, panel, LAYOUTWORDS_STANDS);
    }
    for (uint32_t panel = 0; panel < before->panel_count; panel++) {
        if (layoutwords_find(after, before->panels[panel].name) == after->panel_count) add_moved(result, before, panel, LAYOUTWORDS_CLOSED);
    }
}
