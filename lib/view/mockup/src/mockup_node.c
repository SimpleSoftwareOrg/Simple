#include <string.h>

#include "lib/view/mockup/src/mockup_internal.h"

enum { NODE_FRAME_BYTES = 25, NODE_PROPERTY_BYTES = 4 };

static bool node_is_nav_item(const mockup_node *node) {
    return mockup_is(mockup_str(mockup_components[node->component].name), "NavItem");
}

static bool node_is_left_out(const mockup_work *work, const mockup_node *node, core_str_t key) {
    if (mockup_is(key, "id") || mockup_is(key, "component")) return true;
    if (mockup_is(key, "weight") && work->room->page.root == work->self) return true;
    return mockup_is(key, "route") && node_is_nav_item(node);
}

static bool node_give(mockup_work *work, core_str_t key, core_str_t json) {
    work->bytes += NODE_PROPERTY_BYTES + key.len + json.len;
    if (work->surface == NULL) return true;
    work->told = a2ui_view_prop_json(work->surface, work->scratch, key, json);
    return work->told == A2UI_VIEW_OK;
}

static bool node_begin(mockup_work *work, const mockup_node *node) {
    const char *type = mockup_components[node->component].name;
    core_str_t label;
    mockup_put_label(work, node->name);
    label = core_buf_str(&work->room->words);
    work->bytes += NODE_FRAME_BYTES + label.len + strlen(type);
    if (work->surface == NULL) return true;
    work->told = a2ui_view_begin_component(work->surface, label, mockup_str(type));
    return work->told == A2UI_VIEW_OK;
}

static bool node_end(mockup_work *work, const mockup_node *node) {
    if (node_is_nav_item(node) && !node_give(work, mockup_str("route"), mockup_str("\"\""))) return false;
    return work->room->page.root != work->self || node_give(work, mockup_str("weight"), mockup_str("1"));
}

bool mockup_put_node(mockup_work *work, uint32_t index) {
    const mockup_node *node = &work->room->page.nodes[index];
    work->self = index;
    work->part = node->name;
    if (!node_begin(work, node)) return false;
    for (size_t place = 0; place < json_len(node->json); place++) {
        core_str_t key = json_key_at(node->json, place);
        if (node_is_left_out(work, node, key)) continue;
        if (!mockup_put_property(work, key, json_at(node->json, place))) return false;
        if (!node_give(work, key, core_buf_str(&work->room->json))) return false;
    }
    return node_end(work, node);
}

bool mockup_can_act(const mockup_node *node) {
    for (size_t place = 0; place < json_len(node->json); place++) {
        if (mockup_kind_at(node->component, json_key_at(node->json, place)) == MOCKUP_ACTION) return true;
    }
    return false;
}

static bool node_is_page(const mockup_page *page) {
    core_str_t type = mockup_str(mockup_components[page->nodes[page->root].component].name);
    return mockup_is(type, "Column") || mockup_is(type, "Row") || mockup_is(type, "Card");
}

static bool node_climb(mockup_work *work, uint32_t index) {
    mockup_page *page = &work->room->page;
    uint32_t place = index;
    uint32_t steps = 0;
    bool listed = false;
    while (page->nodes[place].parent != 0 && steps <= page->node_count) {
        listed = listed || page->nodes[place].listed;
        place = page->nodes[place].parent - 1;
        steps++;
    }
    page->nodes[index].in_list = listed;
    return place == page->root && page->nodes[place].parent == 0;
}

bool mockup_link(mockup_work *work) {
    mockup_page *page = &work->room->page;
    work->part = (core_str_t){0};
    page->root = mockup_find(page, mockup_str("root"));
    if (page->root == page->node_count) return mockup_refuse(work, mockup_str("root"), "is missing");
    if (!node_is_page(page)) return mockup_refuse(work, mockup_str("root"), "must be a Column, a Row or a Card");
    work->links = true;
    for (uint32_t index = 0; index < page->node_count; index++) {
        if (!mockup_put_node(work, index)) return false;
    }
    work->links = false;
    work->bytes = 0;
    for (uint32_t index = 0; index < page->node_count; index++) {
        work->part = page->nodes[index].name;
        if (!node_climb(work, index)) return mockup_refuse(work, (core_str_t){0}, "is not reached from root");
    }
    return true;
}
