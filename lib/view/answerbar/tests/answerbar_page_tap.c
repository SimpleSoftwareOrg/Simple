#include <string.h>

#include "lib/view/answerbar/tests/answerbar_page_kit.h"

enum { TAP_NAME = 64 };

static core_str_t tap_str(const char *text) {
    return core_str_from_cstr(text);
}

static bool tap_between(core_str_t text, const char *before, core_str_t *found) {
    core_str_t rest;
    return core_str_split_once(text, tap_str(before), NULL, &rest) && core_str_split_once(rest, tap_str("\""), found, NULL);
}

static bool tap_after_name(core_str_t text, core_str_t name, const char *mark, core_str_t *rest) {
    char room[TAP_NAME];
    core_buf_t quoted;
    if (!core_buf_init(&quoted, room, sizeof room)) return false;
    core_buf_put_char(&quoted, '"');
    core_buf_put_str(&quoted, name);
    core_buf_put_str(&quoted, tap_str(mark));
    return !core_buf_overflow(&quoted) && core_str_split_once(text, core_buf_str(&quoted), NULL, rest);
}

static const a2ui_view_comp_t *tap_component(const answerbar_page *page, core_str_t name) {
    for (size_t index = 0; index < page->surface.comp_count; index++) {
        if (core_str_eq(page->comps[index].comp_id, name)) return &page->comps[index];
    }
    return NULL;
}

static core_str_t tap_json(const answerbar_page *page, const a2ui_view_comp_t *component, const char *key) {
    for (size_t index = 0; component != NULL && index < component->prop_count; index++) {
        const a2ui_view_prop_t *prop = &page->props[component->prop_start + index];
        if (core_str_eq(prop->key, tap_str(key))) return prop->json;
    }
    return (core_str_t){0};
}

static core_str_t tap_below(const answerbar_page *page, const a2ui_view_comp_t *component) {
    core_str_t children = tap_json(page, component, "children");
    return children.len != 0 ? children : tap_json(page, component, "child");
}

static const a2ui_view_comp_t *tap_parent(const answerbar_page *page, core_str_t name) {
    core_str_t rest;
    for (size_t index = 0; index < page->surface.comp_count; index++) {
        if (tap_after_name(tap_below(page, &page->comps[index]), name, "\"", &rest)) return &page->comps[index];
    }
    return NULL;
}

bool answerbar_page_hangs(const answerbar_page *page, core_str_t component) {
    for (size_t step = 0; step < page->surface.comp_count; step++) {
        if (core_str_eq(component, tap_str("root"))) return true;
        const a2ui_view_comp_t *parent = tap_parent(page, component);
        if (parent == NULL) return false;
        component = parent->comp_id;
    }
    return false;
}

static core_str_t tap_scope(const answerbar_page *page, core_str_t name) {
    core_str_t path = {0};
    for (size_t step = 0; step < page->surface.comp_count; step++) {
        const a2ui_view_comp_t *parent = tap_parent(page, name);
        if (parent == NULL || tap_between(tap_below(page, parent), "{\"path\":\"", &path)) return path;
        name = parent->comp_id;
    }
    return path;
}

static core_str_t tap_data(const answerbar_page *page, core_str_t path) {
    for (size_t index = 0; index < page->surface.data_count; index++) {
        if (core_str_eq(page->data[index].path, path)) return page->data[index].json;
    }
    return (core_str_t){0};
}

static size_t tap_end(core_str_t text) {
    bool quoted = text.len != 0 && text.ptr[0] == '"';
    size_t place = quoted ? 1 : 0;
    while (place < text.len && strchr(quoted ? "\"" : ",}]", text.ptr[place]) == NULL) place += text.ptr[place] == '\\' ? 2 : 1;
    if (quoted) place++;
    return place < text.len ? place : text.len;
}

static core_str_t tap_member(core_str_t json, core_str_t key) {
    core_str_t rest;
    if (!tap_after_name(json, key, "\":", &rest)) return (core_str_t){0};
    return (core_str_t){.ptr = rest.ptr, .len = tap_end(rest)};
}

static core_str_t tap_resolve(const answerbar_page *page, core_str_t name, core_str_t path) {
    if (!core_str_starts_with(path, tap_str("/"))) return tap_member(tap_data(page, tap_scope(page, name)), path);
    core_str_t whole = tap_data(page, path);
    if (whole.len != 0) return whole;
    size_t last = path.len;
    while (path.ptr[last - 1] != '/') last--;
    core_str_t key = {.ptr = path.ptr + last, .len = path.len - last};
    return tap_member(tap_data(page, (core_str_t){.ptr = path.ptr, .len = last - 1}), key);
}

static const char *tap_copy(char room[ANSWERBAR_PAGE_VALUE], core_str_t text) {
    size_t bytes = text.len < ANSWERBAR_PAGE_VALUE ? text.len : 0;
    if (bytes != 0) memcpy(room, text.ptr, bytes);
    room[bytes] = '\0';
    return room;
}

const char *answerbar_page_prop(const answerbar_page *page, const char *component, const char *key) {
    static char room[ANSWERBAR_PAGE_VALUE];
    return tap_copy(room, tap_json(page, tap_component(page, tap_str(component)), key));
}

const char *answerbar_page_value(const answerbar_page *page, const char *component, const char *key) {
    static char room[ANSWERBAR_PAGE_VALUE];
    core_str_t name = tap_str(component);
    core_str_t path;
    if (!tap_between(tap_json(page, tap_component(page, name), key), "{\"@path\":\"", &path)) return tap_copy(room, (core_str_t){0});
    return tap_copy(room, tap_resolve(page, name, path));
}

static bool tap_works(const answerbar_page *page, const char *component) {
    return answerbar_page_hangs(page, tap_str(component)) && strcmp(answerbar_page_value(page, component, "@checks"), "true") == 0;
}

bool answerbar_page_tap_from(const answerbar_page *page, const char *component, const char *source, answerbar_press *press) {
    static char room[ANSWERBAR_PAGE_VALUE];
    core_buf_t line;
    core_str_t name;
    core_str_t key;
    core_str_t action = tap_str(answerbar_page_prop(page, component, "action"));
    if (!tap_works(page, component) || !core_buf_init(&line, room, sizeof room)) return false;
    if (!tap_between(action, "\"name\":\"", &name) || !tap_between(action, "\"context\":{\"", &key)) return false;
    core_buf_put_str(&line, tap_str("{\"version\":\"1.0\",\"action\":{\"name\":\""));
    core_buf_put_str(&line, name);
    core_buf_put_str(&line, tap_str("\",\"surfaceId\":\"main\",\"sourceComponentId\":\""));
    core_buf_put_str(&line, tap_str(source));
    core_buf_put_str(&line, tap_str("\",\"timestamp\":\"2026-01-01T00:00:00.000Z\",\"context\":{\""));
    core_buf_put_str(&line, key);
    core_buf_put_str(&line, tap_str("\":"));
    core_buf_put_str(&line, tap_str(answerbar_page_value(page, component, "action")));
    core_buf_put_str(&line, tap_str("}}}"));
    return !core_buf_overflow(&line) && answerbar_page_press(core_buf_cstr(&line), press);
}

bool answerbar_page_tap(const answerbar_page *page, const char *component, answerbar_press *press) {
    return answerbar_page_tap_from(page, component, component, press);
}
