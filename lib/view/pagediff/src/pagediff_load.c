#include "lib/view/pagediff/src/pagediff_internal.h"

enum { MESSAGE_MEMBERS = 2 };

static uint32_t load_find_part(const pagediff_side *side, core_str_t name) {
    for (uint32_t index = 1; index <= side->part_count; index++) {
        if (core_str_eq(side->parts[index].name, name)) return index;
    }
    return 0;
}

static bool load_store_part(pagediff_side *side, core_str_t name, uint32_t item, uint32_t row) {
    uint32_t slot = load_find_part(side, name);
    if (slot == 0) {
        if (side->part_count >= PAGEDIFF_PARTS_MOST) return pagediff_fail(side, PAGEDIFF_TOO_MANY);
        side->part_count++;
        slot = side->part_count;
    }
    side->parts[slot] = (pagediff_part){.name = name, .value = item, .row = row};
    return true;
}

static bool load_one_part(pagediff_side *side, uint32_t item) {
    uint32_t name_node;
    uint32_t kind_node;
    uint32_t row;
    if (side->values[item].kind != JP_BEGIN_OBJ) return pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
    name_node = pagediff_child(side, item, pagediff_text_of("id"));
    kind_node = pagediff_child(side, item, pagediff_text_of("component"));
    if (name_node == 0 || side->values[name_node].kind != JP_STRING || side->values[name_node].text.len == 0) {
        return pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
    }
    if (kind_node == 0 || side->values[kind_node].kind != JP_STRING) return pagediff_fail(side, PAGEDIFF_NOT_KNOWN);
    row = pagediff_component(side->values[kind_node].text);
    if (row == 0) return pagediff_fail(side, PAGEDIFF_NOT_KNOWN);
    return load_store_part(side, side->values[name_node].text, item, row);
}

static bool load_parts(pagediff_side *side, uint32_t list) {
    uint32_t item;
    if (list == 0 || side->values[list].kind != JP_BEGIN_ARR) return pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
    item = side->values[list].first;
    while (item != 0) {
        if (!load_one_part(side, item)) return false;
        item = side->values[item].next;
    }
    return true;
}

static bool load_create_key_ok(core_str_t key) {
    return pagediff_is(key, "surfaceId") || pagediff_is(key, "catalogId") || pagediff_is(key, "sendDataModel") ||
           pagediff_is(key, "components") || pagediff_is(key, "dataModel");
}

static bool load_create(pagediff_side *side, uint32_t body) {
    uint32_t node = side->values[body].first;
    uint32_t list;
    uint32_t data;
    if (side->begun) return pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
    while (node != 0) {
        if (!load_create_key_ok(side->values[node].key)) return pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
        node = side->values[node].next;
    }
    side->begun = true;
    list = pagediff_child(side, body, pagediff_text_of("components"));
    if (list != 0 && !load_parts(side, list)) return false;
    data = pagediff_child(side, body, pagediff_text_of("dataModel"));
    if (data != 0) side->data = data;
    return true;
}

static bool load_data(pagediff_side *side, uint32_t body) {
    uint32_t path_node = pagediff_child(side, body, pagediff_text_of("path"));
    uint32_t value_node = pagediff_child(side, body, pagediff_text_of("value"));
    core_str_t path = {NULL, 0};
    if (path_node != 0) {
        if (side->values[path_node].kind != JP_STRING) return pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
        path = side->values[path_node].text;
    }
    return pagediff_set(side, path, value_node);
}

static bool load_surface(pagediff_side *side, uint32_t body) {
    uint32_t node;
    if (side->values[body].kind != JP_BEGIN_OBJ) return pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
    node = pagediff_child(side, body, pagediff_text_of("surfaceId"));
    if (node == 0 || side->values[node].kind != JP_STRING || side->values[node].text.len == 0) {
        return pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
    }
    if (side->surface.len == 0) {
        side->surface = side->values[node].text;
        return true;
    }
    return core_str_eq(side->surface, side->values[node].text) || pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
}

static bool load_dispatch(pagediff_side *side, uint32_t body) {
    core_str_t key = side->values[body].key;
    if (pagediff_is(key, "createSurface")) return load_create(side, body);
    if (pagediff_is(key, "updateComponents")) {
        return load_parts(side, pagediff_child(side, body, pagediff_text_of("components")));
    }
    if (pagediff_is(key, "updateDataModel")) return load_data(side, body);
    return pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
}

static bool load_message(pagediff_side *side, uint32_t root) {
    uint32_t version = pagediff_child(side, root, pagediff_text_of("version"));
    uint32_t body = side->values[root].first;
    if (side->values[root].kind != JP_BEGIN_OBJ || side->values[root].count != MESSAGE_MEMBERS) return pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
    if (version == 0 || side->values[version].kind != JP_STRING || !pagediff_is(side->values[version].text, "1.0")) {
        return pagediff_fail(side, PAGEDIFF_NOT_A_PAGE);
    }
    if (body == version) body = side->values[body].next;
    return load_surface(side, body) && load_dispatch(side, body);
}

static void load_lines(pagediff_room *room, pagediff_side *side, core_str_t page) {
    core_str_t rest = page;
    core_str_t line = {NULL, 0};
    core_str_t newline = pagediff_text_of("\n");
    bool more = true;
    while (more && side->state == PAGEDIFF_READ) {
        uint32_t root;
        more = core_str_split_once(rest, newline, &line, &rest);
        side->line++;
        line = core_str_trim(line);
        if (line.len == 0) continue;
        root = pagediff_parse(room, side, line);
        if (root != 0) load_message(side, root);
    }
}

static void load_reset(pagediff_side *side) {
    side->surface = (core_str_t){NULL, 0};
    side->work = 0;
    side->pool_used = 0;
    side->value_count = 1;
    side->part_count = 0;
    side->order_count = 0;
    side->data = 0;
    side->line = 0;
    side->state = PAGEDIFF_READ;
    side->begun = false;
    side->values[0] = (pagediff_value){.kind = JP_NULL};
    side->parts[0] = (pagediff_part){0};
}

void pagediff_load(pagediff_room *room, pagediff_side *side, core_str_t page) {
    load_reset(side);
    if (page.len > PAGEDIFF_PAGE_BYTES) {
        pagediff_mark(side, PAGEDIFF_TOO_LONG);
        return;
    }
    load_lines(room, side, page);
    if (side->state != PAGEDIFF_READ) return;
    side->line = 0;
    if (!side->begun) pagediff_mark(side, PAGEDIFF_NOT_A_PAGE);
}
