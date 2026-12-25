#include <string.h>

#include "lib/view/facelist/src/face_list_internal.h"
#include "lib/view/screendoc/screendoc.h"

bool face_list_class_left_out(uint32_t classes_left_out, uint8_t class_number) {
    return class_number == 0 || class_number >= FACE_LIST_CLASS_BITS || ((classes_left_out >> class_number) & 1U) != 0;
}

bool face_list_text_present(core_str_t text) {
    return text.ptr != NULL && text.len > 0;
}

static bool face_list_text_sound(core_str_t text) {
    return text.len == 0 || text.ptr != NULL;
}

bool face_list_check_meta(const face_list_meta *meta) {
    if (meta->name.ptr == NULL || !screendoc_name_sound(meta->name, FACE_LIST_NAME_MAX)) return false;
    if (core_str_eq(meta->name, core_str_from_cstr(screendoc_answers))) return false;
    if (!face_list_text_present(meta->read) || !face_list_text_present(meta->title)) return false;
    return face_list_text_sound(meta->arguments) && face_list_text_sound(meta->icon);
}

face_list_meta face_list_ask_meta(const face_list_ask *ask) {
    return (face_list_meta){
        .name = ask->name,
        .read = ask->read,
        .arguments = ask->arguments,
        .title = ask->title,
        .icon = ask->icon,
        .rows = ask->rows,
    };
}

void face_list_key_str(json_writer_t *writer, const char *key, core_str_t value) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_string(writer, value);
}

void face_list_key_cstr(json_writer_t *writer, const char *key, const char *value) {
    face_list_key_str(writer, key, core_str_from_cstr(value));
}

void face_list_key_u64(json_writer_t *writer, const char *key, uint64_t value) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_u64(writer, value);
}

void face_list_key_bool(json_writer_t *writer, const char *key, bool value) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_bool(writer, value);
}

void face_list_str(json_writer_t *writer, const char *value) {
    json_w_string(writer, core_str_from_cstr(value));
}

void face_list_path_binding(json_writer_t *writer, const char *key, const char *path) {
    json_w_key(writer, core_str_from_cstr(key));
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "@path", path);
    json_w_end_object(writer);
}

void face_list_source_path(char room[FACE_LIST_PATH_MAX], core_str_t name, const char *tail, core_str_t *path) {
    size_t tail_len = strlen(tail);
    room[0] = '/';
    memcpy(room + 1, name.ptr, name.len);
    memcpy(room + 1 + name.len, tail, tail_len);
    *path = (core_str_t){.ptr = room, .len = 1 + name.len + tail_len};
}

static face_list_fault face_list_write_source(json_writer_t *writer, const face_list_meta *meta) {
    face_list_fault fault = FACE_LIST_MADE;
    json_w_key(writer, meta->name);
    json_w_begin_object(writer);
    face_list_key_str(writer, "read", meta->read);
    face_list_key_u64(writer, "rows", meta->rows);
    if (meta->arguments.len > 0 && json_w_ok(writer)) {
        json_w_key(writer, core_str_from_cstr("args"));
        fault = face_list_write_args(writer, meta->arguments);
    }
    json_w_end_object(writer);
    return fault;
}

face_list_fault face_list_write_meta(json_writer_t *writer, const face_list_meta *meta) {
    json_w_key(writer, core_str_from_cstr("metadata"));
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("extensions"));
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("simple_screen"));
    json_w_begin_object(writer);
    face_list_key_str(writer, "title", meta->title);
    face_list_key_str(writer, "icon", meta->icon);
    json_w_key(writer, core_str_from_cstr("sources"));
    json_w_begin_object(writer);
    face_list_fault fault = face_list_write_source(writer, meta);
    json_w_end_object(writer);
    json_w_end_object(writer);
    json_w_end_object(writer);
    json_w_end_object(writer);
    return fault;
}

void face_list_write_template(json_writer_t *writer, const char *part_id, core_str_t path, const char *child) {
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", part_id);
    face_list_key_cstr(writer, "component", "Column");
    json_w_key(writer, core_str_from_cstr("children"));
    json_w_begin_object(writer);
    face_list_key_str(writer, "path", path);
    face_list_key_cstr(writer, "componentId", child);
    json_w_end_object(writer);
    json_w_end_object(writer);
}

void face_list_write_calm(json_writer_t *writer, core_str_t name) {
    char room[FACE_LIST_PATH_MAX];
    core_str_t path;
    face_list_source_path(room, name, "/none", &path);
    face_list_write_template(writer, "calm", path, "calm_t");
    json_w_begin_object(writer);
    face_list_key_cstr(writer, "id", "calm_t");
    face_list_key_cstr(writer, "component", "Text");
    face_list_key_bool(writer, "juiVerbatim", true);
    face_list_path_binding(writer, "text", "text");
    json_w_end_object(writer);
}

face_list_fault face_list_write_finish(json_writer_t *writer, core_buf_t *out, size_t start, face_list_fault fault) {
    if (fault == FACE_LIST_MADE && json_w_done(writer)) return FACE_LIST_MADE;
    core_buf_truncate(out, start);
    if (core_buf_overflow(out)) return FACE_LIST_TOO_LONG;
    return fault == FACE_LIST_MADE ? FACE_LIST_WRONG_ASK : fault;
}
