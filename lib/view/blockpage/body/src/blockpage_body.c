#include "lib/view/blockpage/body/blockpage_body.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/view/screendoc/screendoc.h"
#include "lib/view/screenframe/screenframe_put.h"

static const char *const blockpage_body_links[] = {"child", "trigger", "content"};

static bool blockpage_body_ours(core_str_t name) {
    return core_str_starts_with(name, core_str_from_cstr("c_"));
}

static uint32_t blockpage_body_named(const json_value_t *parts, core_str_t name) {
    uint32_t count = 0;
    for (size_t index = 0; index < json_len(parts); index++) {
        if (core_str_eq(frame_key(json_at(parts, index), "id"), name)) count++;
    }
    return count;
}

static bool blockpage_body_points(const json_value_t *parts, const json_value_t *given) {
    core_str_t name = {0};
    return json_get_str(given, &name) && blockpage_body_ours(name) && blockpage_body_named(parts, name) == 1;
}

static bool blockpage_body_children(const json_value_t *parts, const json_value_t *children) {
    if (children == NULL) return true;
    if (json_type(children) == JSON_OBJECT) return blockpage_body_points(parts, json_obj_get(children, core_str_from_cstr("componentId")));
    for (size_t index = 0; index < json_len(children); index++) {
        if (!blockpage_body_points(parts, json_at(children, index))) return false;
    }
    return json_type(children) == JSON_ARRAY;
}

static bool blockpage_body_part(const json_value_t *parts, const json_value_t *part) {
    if (!blockpage_body_points(parts, json_obj_get(part, core_str_from_cstr("id")))) return false;
    for (size_t index = 0; index < sizeof blockpage_body_links / sizeof *blockpage_body_links; index++) {
        const json_value_t *given = json_obj_get(part, core_str_from_cstr(blockpage_body_links[index]));
        if (json_type(given) == JSON_STRING && !blockpage_body_points(parts, given)) return false;
    }
    return blockpage_body_children(parts, json_obj_get(part, core_str_from_cstr("children")));
}

static bool blockpage_body_read(blockpage_body_out *out, core_str_t text, const json_value_t **into) {
    json_err_t end = json_parse(out->arena, text, NULL, (json_output_t){into, NULL});
    out->full = out->full || end == JSON_E_LIMIT || end == JSON_E_NOMEM;
    return end == JSON_OK;
}

static bool blockpage_body_parts(blockpage_body_out *out, const blockpage_body_in *body) {
    const json_value_t *parts = NULL;
    uint32_t filled = 0;
    if (!blockpage_body_read(out, body->parts, &parts) || json_type(parts) != JSON_ARRAY) return false;
    if (json_len(parts) > SCREENFRAME_ROOM_COMPONENTS || blockpage_body_named(parts, core_str_from_cstr("c_body")) != 1) return false;
    if (blockpage_body_named(parts, core_str_from_cstr("c_foot")) != (body->foot ? 1 : 0)) return false;
    for (size_t index = 0; index < json_len(parts); index++) {
        const json_value_t *part = json_at(parts, index);
        if (!blockpage_body_part(parts, part)) return false;
        if (core_str_eq(frame_key(part, "variant"), core_str_from_cstr("primary"))) filled++;
        core_buf_put_char(out->parts, ',');
        frame_put_value(out->parts, part);
    }
    return filled <= 1;
}

static bool blockpage_body_name_sound(core_str_t name, size_t name_max) {
    if (!screendoc_name_sound(name, name_max)) return false;
    return !core_str_eq(name, core_str_from_cstr("nav")) && !core_str_eq(name, core_str_from_cstr(screendoc_answers));
}

static void blockpage_body_member(blockpage_body_out *out, core_str_t name, const json_value_t *value) {
    core_buf_t *data = out->data;
    size_t base = core_buf_len(out->kept_data);
    core_buf_put_char(data, out->member_count == 0 ? '{' : ',');
    core_buf_put_char(data, '"');
    size_t from = core_buf_len(data);
    core_buf_put_str(data, name);
    frame_put(data, "':", name);
    size_t second = core_buf_len(data);
    frame_put_value(data, value);
    screenframe_member *member = &out->members[out->member_count];
    member->name = (core_str_t){.ptr = out->data_bytes + base + from, .len = name.len};
    member->value = (core_str_t){.ptr = out->data_bytes + base + second, .len = core_buf_len(data) - second};
    out->member_count++;
}

static bool blockpage_body_data(blockpage_body_out *out, const blockpage_body_in *body) {
    const json_value_t *data = NULL;
    out->member_count = 0;
    if (!blockpage_body_read(out, body->data, &data) || json_type(data) != JSON_OBJECT) return false;
    if (json_len(data) > out->members_max) return false;
    for (size_t index = 0; index < json_len(data); index++) {
        if (!blockpage_body_name_sound(json_key_at(data, index), out->name_max)) return false;
        blockpage_body_member(out, json_key_at(data, index), json_at(data, index));
    }
    frame_put(out->data, json_len(data) == 0 ? "{}" : "}", (core_str_t){0});
    return true;
}

bool blockpage_body_check(const blockpage_body_in *body, blockpage_body_out *out) {
    return blockpage_body_parts(out, body) && blockpage_body_data(out, body);
}
