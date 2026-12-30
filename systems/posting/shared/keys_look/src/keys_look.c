#include "lib/base/core/str.h"
#include "systems/posting/shared/keys_look/keys_look.h"

#include "systems/posting/shared/keys_look/src/keys_look_data.h"
#include "systems/posting/shared/keys_look/src/keys_look_parts.h"

static const char KEYS_LOOK_CATALOG[] = "https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json";

static void keys_look_add(core_buf_t *buf, const char *text) {
    core_buf_put_str(buf, core_str_from_cstr(text));
}

static void keys_look_part_open(core_buf_t *buf, const keys_look_part *part, const keys_look_part *before) {
    keys_look_add(buf, before == NULL ? "[{\"id\":\"" : "},{\"id\":\"");
    keys_look_add(buf, part->name);
    keys_look_add(buf, "\",\"component\":\"");
    keys_look_add(buf, part->type);
    keys_look_add(buf, "\"");
}

static void keys_look_part_put(core_buf_t *buf, const keys_look_part *part, const keys_look_part *before) {
    if (before == NULL || !core_str_same(before->name, part->name)) keys_look_part_open(buf, part, before);
    keys_look_add(buf, ",\"");
    keys_look_add(buf, part->key);
    keys_look_add(buf, "\":");
    keys_look_add(buf, part->json);
}

static bool keys_look_parts(core_buf_t *buf) {
    const keys_look_part *before = NULL;
    for (size_t index = 0; keys_look_part_at(index) != NULL; index++) {
        const keys_look_part *part = keys_look_part_at(index);
        keys_look_part_put(buf, part, before);
        before = part;
    }
    keys_look_add(buf, "}]");
    return !core_buf_overflow(buf);
}

static bool keys_look_surface(const keys_look_ask *ask, core_buf_t *screen) {
    if (ask->again) return true;
    return a2ui_encode_create_surface(screen, core_str_from_cstr("1.0"), core_str_from_cstr("keys"),
                                      core_str_from_cstr(KEYS_LOOK_CATALOG)) == A2UI_OUT_OK;
}

static bool keys_look_model(const keys_look_ask *ask, keys_look_room *room, core_buf_t *screen) {
    a2ui_update_data_t message = {.version = core_str_from_cstr("1.0"), .surface_id = core_str_from_cstr("keys")};
    core_buf_t json;
    if (!core_buf_init(&json, room->json, sizeof room->json) || !keys_look_data(ask, room, &json)) return false;
    message.value_json = (core_str_t){.ptr = room->json, .len = core_buf_len(&json)};
    return a2ui_encode_update_data_model(screen, &room->scratch, &message) == A2UI_OUT_OK;
}

static bool keys_look_components(keys_look_room *room, core_buf_t *screen) {
    a2ui_update_components_t message = {.version = core_str_from_cstr("1.0"), .surface_id = core_str_from_cstr("keys")};
    core_buf_t json;
    if (!core_buf_init(&json, room->json, sizeof room->json) || !keys_look_parts(&json)) return false;
    message.components_json = (core_str_t){.ptr = room->json, .len = core_buf_len(&json)};
    return a2ui_encode_update_components(screen, &room->scratch, &message) == A2UI_OUT_OK;
}

static bool keys_look_copy(core_str_t screen, core_buf_t *text) {
    if (core_buf_overflow(text) || text->cap <= text->len || screen.len >= text->cap - text->len) return false;
    core_buf_put_str(text, screen);
    return !core_buf_overflow(text);
}

bool keys_look_write(const keys_look_ask *ask, keys_look_room *room, core_buf_t *text) {
    core_buf_t screen;
    if (ask == NULL || room == NULL || text == NULL) return false;
    if (!core_buf_init(&screen, room->screen, sizeof room->screen)) return false;
    if (!keys_look_surface(ask, &screen) || !keys_look_model(ask, room, &screen)) return false;
    if (!keys_look_components(room, &screen)) return false;
    return keys_look_copy((core_str_t){.ptr = room->screen, .len = core_buf_len(&screen)}, text);
}
