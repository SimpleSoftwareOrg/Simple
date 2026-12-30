#include <string.h>

#include "lib/view/mockup/src/mockup_internal.h"

enum { MESSAGE_MEMBERS = 2 };

typedef bool (*load_fn)(mockup_work *work, const json_value_t *body);

typedef struct load_row {
    const char *name;
    load_fn read;
} load_row;

static const core_str_t load_none = {0};

uint32_t mockup_find(const mockup_page *page, core_str_t name) {
    uint32_t index = 0;
    while (index < page->node_count && !core_str_eq(page->nodes[index].name, name)) index++;
    return index;
}

static bool load_catalog(mockup_work *work, const json_value_t *json, uint32_t row) {
    const json_value_t *given = json_obj_get(json, mockup_str("@catalogId"));
    const char *right = mockup_catalogs[mockup_components[row].catalog];
    if (given == NULL && mockup_components[row].catalog == 0) return true;
    if (mockup_is(mockup_member(json, "@catalogId"), right)) return true;
    return mockup_refuse(work, mockup_str(mockup_components[row].name), "needs the @catalogId of its catalog");
}

static bool load_component(mockup_work *work, const json_value_t *json, uint32_t *row) {
    core_str_t name = mockup_member(json, "component");
    *row = mockup_component_row(name);
    if (*row == mockup_component_count) return mockup_refuse(work, name, "is not a known component");
    if (mockup_is(name, "NavHost") || mockup_is(name, "HistoryButton")) {
        return mockup_refuse(work, name, "acts outside of its page: draw one screen for each state");
    }
    return load_catalog(work, json, *row);
}

static bool load_part(mockup_work *work, const json_value_t *json) {
    mockup_page *page = &work->room->page;
    core_str_t name = mockup_member(json, "id");
    uint32_t row;
    work->part = name;
    if (!mockup_sound(name, MOCKUP_NAME_MAX)) return mockup_refuse(work, load_none, "a part needs an id of 1 to 60 letters, digits and _");
    if (page->node_count == MOCKUP_PARTS_MAX) return mockup_refuse(work, load_none, "is part 301, and 300 is the most");
    if (mockup_find(page, name) < page->node_count) return mockup_refuse(work, load_none, "stands in this page twice");
    if (!load_component(work, json, &row)) return false;
    page->nodes[page->node_count] = (mockup_node){.json = json, .name = name, .component = row};
    page->node_count++;
    return true;
}

static bool load_parts(mockup_work *work, const json_value_t *body) {
    const json_value_t *list = json_obj_get(body, mockup_str("components"));
    if (json_type(list) != JSON_ARRAY) return mockup_refuse(work, mockup_str("components"), "must be a list");
    for (size_t index = 0; index < json_len(list); index++) {
        if (!load_part(work, json_at(list, index))) return false;
    }
    work->part = load_none;
    return true;
}

static bool load_good_key(core_str_t key) {
    return mockup_sound(key, MOCKUP_NAME_MAX) && !mockup_is(key, "__proto__") && !mockup_is(key, "constructor") && !mockup_is(key, "prototype");
}

static bool load_has_datum(const mockup_page *page, core_str_t key) {
    for (uint32_t index = 0; index < page->data_count; index++) {
        if (core_str_eq(page->data[index].name, key)) return true;
    }
    return false;
}

static bool load_datum(mockup_work *work, core_str_t key, const json_value_t *value) {
    mockup_page *page = &work->room->page;
    if (!load_good_key(key)) return mockup_refuse(work, key, "cannot be a name in the data");
    if (json_type(value) == JSON_NULL) return mockup_refuse(work, key, "has no value: leave it out");
    if (load_has_datum(page, key)) return mockup_refuse(work, key, "is written twice in the data");
    if (page->data_count == MOCKUP_DATA_MAX) return mockup_refuse(work, key, "is name 65 in the data, and 64 is the most");
    page->data[page->data_count] = (mockup_datum){.name = key, .json = value};
    page->data_count++;
    return true;
}

static bool load_values(mockup_work *work, const json_value_t *object) {
    if (json_type(object) != JSON_OBJECT) return mockup_refuse(work, mockup_str("the data"), "must be one object");
    for (size_t index = 0; index < json_len(object); index++) {
        if (!load_datum(work, json_key_at(object, index), json_at(object, index))) return false;
    }
    return true;
}

static bool load_same(mockup_work *work, const json_value_t *body) {
    const mockup_page *page = &work->room->page;
    if (page->begun && core_str_eq(mockup_member(body, "surfaceId"), page->surface)) return true;
    return mockup_refuse(work, mockup_str("surfaceId"), "must be the one of createSurface, which comes first");
}

static bool load_create_key(mockup_work *work, const json_value_t *body, size_t index) {
    core_str_t key = json_key_at(body, index);
    if (mockup_is(key, "components")) return load_parts(work, body);
    if (mockup_is(key, "dataModel")) return load_values(work, json_at(body, index));
    if (mockup_is(key, "surfaceId") || mockup_is(key, "catalogId") || mockup_is(key, "sendDataModel")) return true;
    return mockup_refuse(work, key, "is not known in createSurface");
}

static bool load_create(mockup_work *work, const json_value_t *body) {
    mockup_page *page = &work->room->page;
    if (page->begun) return mockup_refuse(work, mockup_str("createSurface"), "stands here twice");
    page->surface = mockup_member(body, "surfaceId");
    if (page->surface.len == 0) return mockup_refuse(work, mockup_str("surfaceId"), "is missing");
    if (!mockup_is(mockup_member(body, "catalogId"), mockup_catalogs[0])) {
        return mockup_refuse(work, mockup_str("catalogId"), "must be the basic catalog of A2UI 1.0");
    }
    page->begun = true;
    for (size_t index = 0; index < json_len(body); index++) {
        if (!load_create_key(work, body, index)) return false;
    }
    return true;
}

static bool load_update(mockup_work *work, const json_value_t *body) {
    return load_same(work, body) && load_parts(work, body);
}

static bool load_data(mockup_work *work, const json_value_t *body) {
    const json_value_t *path = json_obj_get(body, mockup_str("path"));
    if (!load_same(work, body)) return false;
    if (path != NULL && !mockup_is(mockup_member(body, "path"), "/")) {
        return mockup_refuse(work, load_none, "write the data in one piece, without a path");
    }
    return load_values(work, json_obj_get(body, mockup_str("value")));
}

static bool load_message(mockup_work *work, const json_value_t *line) {
    static const load_row rows[] = {{"createSurface", load_create}, {"updateComponents", load_update}, {"updateDataModel", load_data}};
    if (json_len(line) != MESSAGE_MEMBERS || !mockup_is(mockup_member(line, "version"), "1.0")) {
        return mockup_refuse(work, load_none, "a line is not one message of version 1.0");
    }
    for (uint32_t row = 0; row < sizeof rows / sizeof *rows; row++) {
        const json_value_t *body = json_obj_get(line, mockup_str(rows[row].name));
        if (json_type(body) == JSON_OBJECT) return rows[row].read(work, body);
    }
    return mockup_refuse(work, load_none, "a line is a message that a mockup cannot have");
}

static bool load_line(mockup_work *work, core_str_t line) {
    static const json_limits_t limits = {MOCKUP_DEPTH_MAX, MOCKUP_PAGE_MAX, MOCKUP_PAGE_MAX, MOCKUP_VALUES_MAX};
    const json_value_t *json = NULL;
    if (core_str_trim(line).len == 0) return true;
    work->part = load_none;
    if (json_parse(&work->room->arena, line, &limits, (json_output_t){&json, NULL}) != JSON_OK) {
        return mockup_refuse(work, load_none, "a line is not JSON, too deep or too large");
    }
    return load_message(work, json);
}

bool mockup_load(mockup_work *work, core_str_t text) {
    mockup_page *page = &work->room->page;
    core_str_t rest = text;
    memset(page, 0, sizeof *page);
    work->part = load_none;
    if (text.len > MOCKUP_PAGE_MAX) return mockup_refuse(work, load_none, "has more than 49152 bytes");
    if (!core_arena_init(&work->room->arena, work->room->bytes, sizeof work->room->bytes)) return false;
    while (rest.len > 0) {
        core_str_t line;
        core_str_halve(rest, mockup_str("\n"), &line, &rest);
        if (!load_line(work, line)) return false;
    }
    return page->begun || mockup_refuse(work, load_none, "has no createSurface");
}
