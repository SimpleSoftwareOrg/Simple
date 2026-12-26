#include "lib/view/blockpage/src/blockpage_internal.h"

static const char *const body_links[] = {"child", "trigger", "content"};

static bool body_ours(core_str_t name) {
    return core_str_starts_with(name, core_str_from_cstr("c_"));
}

static uint32_t body_named(const json_value_t *parts, core_str_t name) {
    uint32_t count = 0;
    for (size_t index = 0; index < json_len(parts); index++) {
        if (core_str_eq(frame_key(json_at(parts, index), "id"), name)) count++;
    }
    return count;
}

static bool body_points(const json_value_t *parts, const json_value_t *given) {
    core_str_t name = {0};
    return json_get_str(given, &name) && body_ours(name) && body_named(parts, name) == 1;
}

static bool body_children(const json_value_t *parts, const json_value_t *children) {
    if (children == NULL) return true;
    if (json_type(children) == JSON_OBJECT) return body_points(parts, json_obj_get(children, core_str_from_cstr("componentId")));
    for (size_t index = 0; index < json_len(children); index++) {
        if (!body_points(parts, json_at(children, index))) return false;
    }
    return json_type(children) == JSON_ARRAY;
}

static bool body_part(const json_value_t *parts, const json_value_t *part) {
    if (!body_points(parts, json_obj_get(part, core_str_from_cstr("id")))) return false;
    for (size_t index = 0; index < sizeof body_links / sizeof *body_links; index++) {
        const json_value_t *given = json_obj_get(part, core_str_from_cstr(body_links[index]));
        if (json_type(given) == JSON_STRING && !body_points(parts, given)) return false;
    }
    return body_children(parts, json_obj_get(part, core_str_from_cstr("children")));
}

static bool body_read(blockpage_work *work, core_str_t text, const json_value_t **into) {
    json_err_t end = json_parse(work->arena, text, NULL, into, NULL);
    work->full = work->full || end == JSON_E_LIMIT || end == JSON_E_NOMEM;
    return end == JSON_OK;
}

static bool body_parts(blockpage_work *work, const blockpage_body *body) {
    const json_value_t *parts = NULL;
    uint32_t filled = 0;
    if (!body_read(work, body->parts, &parts) || json_type(parts) != JSON_ARRAY) return false;
    if (json_len(parts) > SCREENFRAME_ROOM_COMPONENTS || body_named(parts, core_str_from_cstr("c_body")) != 1) return false;
    if (body_named(parts, core_str_from_cstr("c_foot")) != (body->foot ? 1 : 0)) return false;
    for (size_t index = 0; index < json_len(parts); index++) {
        const json_value_t *part = json_at(parts, index);
        if (!body_part(parts, part)) return false;
        if (core_str_eq(frame_key(part, "variant"), core_str_from_cstr("primary"))) filled++;
        core_buf_put_char(&work->parts, ',');
        json_write(&work->parts, part);
    }
    return filled <= 1;
}

static bool body_name_sound(core_str_t name) {
    if (!screendoc_name_sound(name, BLOCKPAGE_NAME_BYTES)) return false;
    return !core_str_eq(name, core_str_from_cstr("nav")) && !core_str_eq(name, core_str_from_cstr(screendoc_answers));
}

static void body_member(blockpage_work *work, core_str_t name, const json_value_t *value) {
    blockpage *build = work->build;
    core_buf_t *out = &work->data;
    size_t base = core_buf_len(&build->data);
    core_buf_put_char(out, build->body_members == 0 ? '{' : ',');
    core_buf_put_char(out, '"');
    size_t from = core_buf_len(out);
    core_buf_put_str(out, name);
    frame_put(out, "':", name);
    size_t second = core_buf_len(out);
    json_write(out, value);
    screenframe_member *member = &build->body[build->body_members];
    member->name = (core_str_t){.ptr = build->data_bytes + base + from, .len = name.len};
    member->value = (core_str_t){.ptr = build->data_bytes + base + second, .len = core_buf_len(out) - second};
    build->body_members++;
}

static bool body_data(blockpage_work *work, const blockpage_body *body) {
    const json_value_t *data = NULL;
    work->build->body_members = 0;
    if (!body_read(work, body->data, &data) || json_type(data) != JSON_OBJECT) return false;
    if (json_len(data) > BLOCKPAGE_BODY_MEMBERS) return false;
    for (size_t index = 0; index < json_len(data); index++) {
        if (!body_name_sound(json_key_at(data, index))) return false;
        body_member(work, json_key_at(data, index), json_at(data, index));
    }
    frame_put(&work->data, json_len(data) == 0 ? "{}" : "}", (core_str_t){0});
    return true;
}

bool blockpage_body_whole(blockpage_work *work, const blockpage_body *body) {
    if (!body_parts(work, body) || !body_data(work, body)) return false;
    work->full = core_buf_overflow(&work->parts) || core_buf_overflow(&work->data);
    if (!blockpage_weigh_parts(work) || !blockpage_weigh_data(work, 0)) return false;
    work->piece.all.cost[BLOCKPAGE_DRAWN] = work->piece.all.cost[BLOCKPAGE_COMPONENTS];
    work->piece.all.cost[BLOCKPAGE_VALUES]--;
    return true;
}
