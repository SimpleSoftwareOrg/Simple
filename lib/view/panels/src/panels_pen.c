#include "lib/view/panels/src/panels_internal.h"

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"

static bool is_part_name(core_str_t part) {
    if (part.len > PANELS_PART_NAME_MAX) return false;
    for (size_t index = 0; index < part.len; index++) {
        unsigned char sign = (unsigned char)part.ptr[index];
        if ((sign < 'a' || sign > 'z') && (sign < '0' || sign > '9') && sign != '_') return false;
    }
    return true;
}

static core_str_t id_of(const panels_pen *pen, core_str_t part, core_buf_t *label) {
    core_buf_put_str(label, core_str_from_cstr(pen->panel));
    core_buf_put_char(label, 'C');
    if (part.len > 0) core_buf_put_char(label, '_');
    if (part.len == 0 && pen->in_list) core_buf_put_str(label, core_str_from_cstr("_Body"));
    core_buf_put_str(label, part);
    return core_buf_str(label);
}

static void put_id(const panels_pen *pen, json_writer_t *writer, core_str_t part) {
    char bytes[PANELS_ID_MAX];
    core_buf_t label;
    if (core_buf_init(&label, bytes, sizeof bytes)) json_w_string(writer, id_of(pen, part, &label));
}

static void set_children(panels_pen *pen, const char *key, const json_writer_t *writer, const core_buf_t *json) {
    if (pen->fault != A2UI_VIEW_OK) return;
    pen->fault = A2UI_VIEW_CAP_TEXT;
    if (json_w_done(writer)) pen->fault = a2ui_view_prop_json(pen->surface, pen->scratch, core_str_from_cstr(key), core_buf_str(json));
}

void panels_part(panels_pen *pen, const char *part, const char *type) {
    core_str_t name = core_str_from_cstr(part);
    char bytes[PANELS_ID_MAX];
    core_buf_t label;
    if (pen->fault != A2UI_VIEW_OK) return;
    if (!is_part_name(name) || (name.len == 0) == pen->begun || !core_buf_init(&label, bytes, sizeof bytes)) {
        pen->fault = A2UI_VIEW_BAD_ARG;
        return;
    }
    pen->begun = true;
    pen->fault = a2ui_view_begin_component(pen->surface, id_of(pen, name, &label), core_str_from_cstr(type));
}

void panels_prop(panels_pen *pen, const char *key, const char *json) {
    if (pen->fault != A2UI_VIEW_OK) return;
    pen->fault = a2ui_view_prop_json(pen->surface, pen->scratch, core_str_from_cstr(key), core_str_from_cstr(json));
}

void panels_text(panels_pen *pen, const char *key, core_str_t text) {
    if (pen->fault != A2UI_VIEW_OK) return;
    pen->fault = a2ui_view_prop_str(pen->surface, pen->scratch, core_str_from_cstr(key), text);
}

void panels_child(panels_pen *pen, const char *part) {
    json_writer_t writer;
    core_buf_t json;
    if (!core_buf_init(&json, pen->room->json, sizeof pen->room->json) || !json_w_init(&writer, &json)) return;
    put_id(pen, &writer, core_str_from_cstr(part));
    set_children(pen, "child", &writer, &json);
}

void panels_children(panels_pen *pen, const char *parts) {
    core_str_t rest = core_str_from_cstr(parts);
    core_str_t part;
    json_writer_t writer;
    core_buf_t json;
    if (!core_buf_init(&json, pen->room->json, sizeof pen->room->json) || !json_w_init(&writer, &json)) return;
    json_w_begin_array(&writer);
    while (rest.len > 0) {
        (void)core_str_split_once(rest, core_str_from_cstr(" "), &part, &rest);
        put_id(pen, &writer, part);
    }
    json_w_end_array(&writer);
    set_children(pen, "children", &writer, &json);
}

void panels_wrap(panels_pen *pen) {
    json_writer_t writer;
    core_buf_t json;
    panels_part(pen, "", "List");
    pen->begun = false;
    pen->in_list = true;
    if (!core_buf_init(&json, pen->room->json, sizeof pen->room->json) || !json_w_init(&writer, &json)) return;
    json_w_begin_array(&writer);
    put_id(pen, &writer, (core_str_t){0});
    json_w_end_array(&writer);
    set_children(pen, "children", &writer, &json);
}

static core_str_t path_of(const panels_pen *pen, const char *path, core_buf_t *place) {
    core_buf_put_char(place, '/');
    core_buf_put_str(place, core_str_from_cstr(pen->panel));
    core_buf_put_str(place, core_str_from_cstr("C/"));
    core_buf_put_str(place, core_str_from_cstr(path));
    return core_buf_str(place);
}

void panels_list(panels_pen *pen, const char *path, const char *part) {
    char bytes[PANELS_ID_MAX];
    json_writer_t writer;
    core_buf_t place;
    core_buf_t json;
    if (!core_buf_init(&json, pen->room->json, sizeof pen->room->json) || !json_w_init(&writer, &json)) return;
    if (!core_buf_init(&place, bytes, sizeof bytes)) return;
    json_w_begin_object(&writer);
    json_w_key(&writer, core_str_from_cstr("path"));
    json_w_string(&writer, path_of(pen, path, &place));
    json_w_key(&writer, core_str_from_cstr("componentId"));
    put_id(pen, &writer, core_str_from_cstr(part));
    json_w_end_object(&writer);
    if (core_buf_overflow(&place)) pen->fault = A2UI_VIEW_BAD_ARG;
    set_children(pen, "children", &writer, &json);
}

void panels_data(panels_pen *pen, const char *path, core_str_t json) {
    char bytes[PANELS_ID_MAX];
    core_buf_t place;
    if (pen->fault != A2UI_VIEW_OK || !core_buf_init(&place, bytes, sizeof bytes)) return;
    (void)path_of(pen, path, &place);
    pen->fault = core_buf_overflow(&place) ? A2UI_VIEW_BAD_ARG
                                           : a2ui_view_set_data_json(pen->surface, pen->scratch, core_buf_str(&place), json);
}
