#include <string.h>

#include "lib/view/newmark/tests/newmark_kit.h"

enum { TAP_SPOTS = 96, TAP_ROOM = 1024 };

typedef struct tap_spot {
    const a2ui_view_comp_t *part;
    const struct tap_spot *above;
    core_str_t scope;
} tap_spot;

typedef struct tap_page {
    const newmark_kit *kit;
    const a2ui_view_surface_t *surface;
    tap_spot spots[TAP_SPOTS];
    size_t count;
} tap_page;

static tap_page tap_drawn;

static core_str_t tap_str(const char *text) {
    return core_str_from_cstr(text);
}

static core_str_t tap_from(core_str_t text, size_t place) {
    return (core_str_t){.ptr = text.ptr + place, .len = text.len - place};
}

static core_str_t tap_inside(core_str_t json) {
    if (json.len < 2 || json.ptr[0] != '"') return (core_str_t){0};
    return (core_str_t){.ptr = json.ptr + 1, .len = json.len - 2};
}

static size_t tap_quoted(core_str_t text) {
    size_t place = 1;
    while (place < text.len && text.ptr[place] != '"') place += text.ptr[place] == '\\' ? 2 : 1;
    return place < text.len ? place + 1 : text.len;
}

static size_t tap_length(core_str_t text) {
    uint32_t depth = 0;
    size_t place = 0;
    while (place < text.len) {
        char sign = text.ptr[place];
        if (depth == 0 && strchr(",:]}", sign) != NULL) return place;
        if (sign == '{' || sign == '[') depth++;
        if (sign == '}' || sign == ']') depth--;
        place += sign == '"' ? tap_quoted(tap_from(text, place)) : 1;
    }
    return place;
}

static bool tap_next(core_str_t *rest, core_str_t *value) {
    if (rest->len < 2) return false;
    core_str_t text = tap_from(*rest, 1);
    *value = (core_str_t){.ptr = text.ptr, .len = tap_length(text)};
    *rest = tap_from(text, value->len);
    return value->len > 0;
}

static core_str_t tap_member(core_str_t object, core_str_t key) {
    core_str_t name;
    core_str_t value;
    if (!core_str_starts_with(object, tap_str("{"))) return (core_str_t){0};
    while (tap_next(&object, &name) && tap_next(&object, &value)) {
        if (core_str_eq(tap_inside(name), key)) return value;
    }
    return (core_str_t){0};
}

static core_str_t tap_at(const tap_page *page, core_str_t scope, core_str_t path) {
    if (!core_str_starts_with(path, tap_str("/"))) return tap_member(scope, path);
    if (core_str_eq(path, tap_str(page->kit->typed_path))) return tap_str(page->kit->typed);
    for (size_t index = 0; index < page->surface->data_count; index++) {
        if (core_str_eq(page->surface->mem.data[index].path, path)) return page->surface->mem.data[index].json;
    }
    return (core_str_t){0};
}

static core_str_t tap_value(const tap_page *page, const tap_spot *spot, core_str_t json) {
    core_str_t path = tap_inside(tap_member(json, tap_str("@path")));
    return path.len == 0 ? json : tap_at(page, spot->scope, path);
}

static core_str_t tap_prop(const tap_page *page, const tap_spot *spot, const char *key) {
    for (size_t index = 0; index < spot->part->prop_count; index++) {
        const a2ui_view_prop_t *prop = &page->surface->mem.props[spot->part->prop_start + index];
        if (core_str_eq(prop->key, tap_str(key))) return prop->json;
    }
    return (core_str_t){0};
}

static void tap_add(tap_page *page, const tap_spot *above, core_str_t name, core_str_t scope) {
    for (size_t index = 0; index < page->surface->comp_count && page->count < TAP_SPOTS; index++) {
        const a2ui_view_comp_t *part = &page->surface->mem.comps[index];
        if (!core_str_eq(part->comp_id, name)) continue;
        page->spots[page->count] = (tap_spot){.part = part, .above = above, .scope = scope};
        page->count++;
        return;
    }
}

static void tap_below(tap_page *page, const tap_spot *spot) {
    core_str_t children = tap_prop(page, spot, "children");
    core_str_t name = tap_inside(tap_member(children, tap_str("componentId")));
    core_str_t path = tap_inside(tap_member(children, tap_str("path")));
    core_str_t rest = path.len == 0 ? children : tap_at(page, spot->scope, path);
    core_str_t item;
    while (tap_next(&rest, &item)) {
        if (path.len == 0) tap_add(page, spot, tap_inside(item), spot->scope);
        if (path.len != 0) tap_add(page, spot, name, item);
    }
    tap_add(page, spot, tap_inside(tap_prop(page, spot, "child")), spot->scope);
}

static const tap_page *tap_walk(const newmark_kit *kit) {
    tap_page *page = &tap_drawn;
    page->kit = kit;
    page->surface = newmark_kit_surface(kit);
    page->count = 0;
    tap_add(page, NULL, tap_str("root"), (core_str_t){0});
    for (size_t index = 0; index < page->count; index++) tap_below(page, &page->spots[index]);
    return page;
}

static const tap_spot *tap_find(const tap_page *page, const char *key, const char *words) {
    for (size_t index = 0; index < page->count; index++) {
        const tap_spot *spot = &page->spots[index];
        if (core_str_eq(tap_inside(tap_value(page, spot, tap_prop(page, spot, key))), tap_str(words))) return spot;
    }
    return NULL;
}

static bool tap_ready(const tap_page *page, const tap_spot *spot) {
    core_str_t checks = tap_prop(page, spot, "@checks");
    core_str_t check;
    while (tap_next(&checks, &check)) {
        core_str_t condition = tap_member(check, tap_str("condition"));
        if (!core_str_eq(tap_value(page, spot, condition), tap_str("true"))) return false;
    }
    return true;
}

static const tap_spot *tap_button(const tap_page *page, const char *words) {
    const tap_spot *spot = tap_find(page, "text", words);
    if (spot == NULL || spot->above == NULL || !core_str_eq(spot->above->part->type, tap_str("Button"))) return NULL;
    return tap_ready(page, spot->above) ? spot->above : NULL;
}

static const char *tap_context(const tap_page *page, const tap_spot *button, core_str_t context) {
    static char room[TAP_ROOM];
    core_buf_t line;
    core_str_t name;
    core_str_t value;
    if (!core_buf_init(&line, room, sizeof room)) return "";
    for (const char *mark = "{"; tap_next(&context, &name) && tap_next(&context, &value); mark = ",") {
        core_buf_put_str(&line, tap_str(mark));
        core_buf_put_str(&line, name);
        core_buf_put_str(&line, tap_str(":"));
        core_buf_put_str(&line, tap_value(page, button, value));
    }
    core_buf_put_str(&line, tap_str("}"));
    return core_buf_overflow(&line) ? "" : core_buf_cstr(&line);
}

static const char *tap_copy(char room[TAP_ROOM], core_str_t text) {
    core_buf_t line;
    if (!core_buf_init(&line, room, TAP_ROOM)) return "";
    core_buf_put_str(&line, text);
    return core_buf_overflow(&line) ? "" : core_buf_cstr(&line);
}

bool newmark_kit_sees(const newmark_kit *kit, const char *words) {
    const tap_page *page = tap_walk(kit);
    return tap_find(page, "text", words) != NULL || tap_find(page, "label", words) != NULL;
}

newmark_told newmark_kit_tap(newmark_kit *kit, const char *words) {
    static char room[TAP_ROOM];
    const tap_page *page = tap_walk(kit);
    const tap_spot *button = tap_button(page, words);
    if (button == NULL) return NEWMARK_NOTHING;
    core_str_t event = tap_member(tap_prop(page, button, "action"), tap_str("event"));
    const char *name = tap_copy(room, tap_inside(tap_member(event, tap_str("name"))));
    const char *context = tap_context(page, button, tap_member(event, tap_str("context")));
    kit->typed_path[0] = '\0';
    return newmark_kit_press(kit, name, context);
}

const char *newmark_kit_link(const newmark_kit *kit, const char *words) {
    static char room[TAP_ROOM];
    const tap_page *page = tap_walk(kit);
    const tap_spot *button = tap_button(page, words);
    if (button == NULL) return "no button";
    core_str_t call = tap_member(tap_prop(page, button, "action"), tap_str("functionCall"));
    if (!core_str_eq(tap_inside(tap_member(call, tap_str("@call"))), tap_str("openUrl"))) return "no link";
    core_str_t url = tap_member(tap_member(call, tap_str("args")), tap_str("url"));
    return tap_copy(room, tap_inside(tap_value(page, button, url)));
}

bool newmark_kit_type(newmark_kit *kit, const char *label, const char *text) {
    const tap_page *page = tap_walk(kit);
    const tap_spot *field = tap_find(page, "label", label);
    core_buf_t path;
    core_buf_t typed;
    if (field == NULL || !core_str_eq(field->part->type, tap_str("TextField"))) return false;
    if (!core_buf_init(&path, kit->typed_path, sizeof kit->typed_path) || !core_buf_init(&typed, kit->typed, sizeof kit->typed)) return false;
    core_buf_put_str(&path, tap_inside(tap_member(tap_prop(page, field, "value"), tap_str("@path"))));
    core_buf_put_str(&typed, tap_str("\""));
    core_buf_put_str(&typed, tap_str(text));
    core_buf_put_str(&typed, tap_str("\""));
    return core_buf_len(&path) > 0 && !core_buf_overflow(&path) && !core_buf_overflow(&typed);
}
