#include "apps/factory/panels/parts/src/parts_internal.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"

enum { PRESS_NAME_ROOM = 64, PRESS_PATH_ROOM = 96 };

void parts_note_fault(panels_pen *pen) {
    if (pen->fault == A2UI_VIEW_OK) pen->fault = A2UI_VIEW_BAD_ARG;
}

bool parts_fail(panels_pen *pen) {
    parts_note_fault(pen);
    return false;
}

const char *parts_name(panels_pen *pen, const char *part, const char *end, char room[PARTS_NAME_ROOM]) {
    core_buf_t name;
    if (!core_buf_init(&name, room, PARTS_NAME_ROOM)) return "";
    core_buf_put_str(&name, core_str_from_cstr(part));
    core_buf_put_str(&name, core_str_from_cstr(end));
    if (core_buf_overflow(&name)) parts_note_fault(pen);
    return room;
}

void parts_words(panels_pen *pen, const char *part, core_str_t words, const char *look) {
    panels_part(pen, part, "Text");
    panels_text(pen, "text", words);
    panels_prop(pen, "juiVerbatim", "true");
    if (look[0] != '\0') panels_text(pen, "variant", core_str_from_cstr(look));
}

void parts_path(panels_pen *pen, const char *key, const char *path) {
    char bytes[PRESS_PATH_ROOM];
    core_buf_t json;
    if (!core_buf_init(&json, bytes, sizeof bytes)) return;
    core_buf_put_str(&json, core_str_from_cstr("{\"@path\":\"/"));
    core_buf_put_str(&json, core_str_from_cstr(pen->panel));
    core_buf_put_str(&json, core_str_from_cstr("C/"));
    core_buf_put_str(&json, core_str_from_cstr(path));
    core_buf_put_str(&json, core_str_from_cstr("\"}"));
    if (core_buf_overflow(&json)) parts_note_fault(pen);
    panels_prop(pen, key, bytes);
}

static void press_name(const panels_pen *pen, const char *word, json_writer_t *writer) {
    char bytes[PRESS_NAME_ROOM];
    core_buf_t name;
    if (!core_buf_init(&name, bytes, sizeof bytes)) return;
    core_buf_put_str(&name, core_str_from_cstr(pen->panel));
    core_buf_put_char(&name, '.');
    core_buf_put_str(&name, core_str_from_cstr(word));
    json_w_key(writer, core_str_from_cstr("name"));
    json_w_string(writer, core_buf_overflow(&name) ? (core_str_t){0} : core_buf_str(&name));
}

static void press_values(const parts_press *press, bool with_key, json_writer_t *writer) {
    json_w_key(writer, core_str_from_cstr("context"));
    json_w_begin_object(writer);
    for (uint32_t index = 0; index < press->count; index++) {
        json_w_key(writer, core_str_from_cstr(press->values[index].name));
        json_w_string(writer, press->values[index].text);
    }
    if (with_key) {
        json_w_key(writer, core_str_from_cstr("row"));
        json_w_begin_object(writer);
        json_w_key(writer, core_str_from_cstr("@path"));
        json_w_string(writer, core_str_from_cstr("id"));
        json_w_end_object(writer);
    }
    json_w_end_object(writer);
}

void parts_action(panels_pen *pen, const parts_press *press, bool with_key) {
    json_writer_t writer;
    core_buf_t json;
    if (press->word == NULL || press->word[0] == '\0' || press->count + (with_key ? 1 : 0) > PARTS_VALUES_MOST) parts_note_fault(pen);
    if (pen->fault != A2UI_VIEW_OK) return;
    if (!core_buf_init(&json, pen->room->json, sizeof pen->room->json) || !json_w_init(&writer, &json)) return;
    json_w_begin_object(&writer);
    json_w_key(&writer, core_str_from_cstr("event"));
    json_w_begin_object(&writer);
    press_name(pen, press->word, &writer);
    press_values(press, with_key, &writer);
    json_w_end_object(&writer);
    json_w_end_object(&writer);
    if (json_w_done(&writer)) {
        panels_prop(pen, "action", core_buf_cstr(&json));
    } else {
        parts_note_fault(pen);
    }
}
