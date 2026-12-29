#include <string.h>

#include "apps/club/clubd/press_form/src/press_form_internal.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "systems/front/system/front_needs.h"

enum { TELL_ARENA_BYTES = PRESSFIELDS_ARENA_BYTES };

static void tell_text(json_writer_t *writer, const char *name, const char *words) {
    json_w_key(writer, core_str_from_cstr(name));
    if (words == NULL) json_w_null(writer);
    else json_w_string(writer, core_str_from_cstr(words));
}

static void tell_flag(json_writer_t *writer, const char *name, bool flag) {
    json_w_key(writer, core_str_from_cstr(name));
    json_w_bool(writer, flag);
}

static void tell_range(json_writer_t *writer, const pressfields_field *field) {
    if (field->kind != PRESSFIELDS_NUMBER && field->kind != PRESSFIELDS_DECIMAL && field->kind != PRESSFIELDS_MONEY) return;
    json_w_key(writer, core_str_from_cstr("least"));
    json_w_i64(writer, field->low);
    json_w_key(writer, core_str_from_cstr("most"));
    json_w_i64(writer, field->high);
}

static void tell_choices(json_writer_t *writer, const pressfields_field *field) {
    core_str_t one = {0};
    if (field->read != NULL) tell_text(writer, "choices_from", field->read);
    if (field->choices == NULL) return;
    json_w_key(writer, core_str_from_cstr("choices"));
    json_w_begin_array(writer);
    for (size_t index = 0; index < json_len(field->choices); index++) {
        if (json_get_str(json_at(field->choices, index), &one)) json_w_string(writer, one);
    }
    json_w_end_array(writer);
}

static void tell_field(json_writer_t *writer, const pressfields_field *field) {
    json_w_begin_object(writer);
    json_w_key(writer, core_str_from_cstr("name"));
    json_w_string(writer, field->name);
    tell_text(writer, "kind", pressfields_kind_word(field->kind));
    tell_flag(writer, "required", field->required);
    tell_range(writer, field);
    if (field->kind == PRESSFIELDS_WORDS || field->kind == PRESSFIELDS_LONG) {
        json_w_key(writer, core_str_from_cstr("bytes"));
        json_w_u64(writer, field->byte_limit);
    }
    tell_choices(writer, field);
    json_w_end_object(writer);
}

static void tell_fields(json_writer_t *writer, const pressfields *fields) {
    json_w_key(writer, core_str_from_cstr("fields"));
    json_w_begin_array(writer);
    for (uint32_t index = 0; index < fields->count; index++) {
        const pressfields_field *field = &fields->rows[index];
        if (field->filled != PRESSFIELDS_SERVER && field->kind != PRESSFIELDS_NOT_HERE) tell_field(writer, field);
    }
    json_w_end_array(writer);
}

static const char *tell_need(const front_press_name *name) {
    static const char *const words[] = {"", "everybody on the list", "their own", "owners", "a right in an area"};
    const may_need *need = may_need_of(&front_needs, core_str_from_cstr(name->deed));
    return need == NULL || need->kind >= sizeof words / sizeof words[0] ? "" : words[need->kind];
}

bool press_form_tell(const front_press_name *name, core_buf_t *out) {
    static _Alignas(CORE_ARENA_MAX_ALIGN) unsigned char bytes[TELL_ARENA_BYTES];
    static pressfields fields;
    core_arena_t arena;
    json_writer_t writer;
    const face_deed *deed = press_form_deed(name);
    bool opened = name->opened == FRONT_PRESS_AT_ONCE || name->opened == FRONT_PRESS_ASKED;
    if (deed == NULL || !opened || !core_arena_init(&arena, bytes, sizeof bytes) || !press_form_describe(name, &fields, &arena)) return false;
    if (!json_w_init(&writer, out)) return false;
    json_w_begin_object(&writer);
    tell_text(&writer, "action", name->deed);
    tell_text(&writer, "button", deed->verb);
    tell_text(&writer, "who", tell_need(name));
    tell_flag(&writer, "asks_first", name->opened == FRONT_PRESS_ASKED);
    tell_text(&writer, "taken_back_by", deed->undo);
    tell_text(&writer, "why_open", name->why);
    tell_fields(&writer, &fields);
    json_w_end_object(&writer);
    return json_w_done(&writer);
}

static bool merge_put(core_buf_t *out, core_str_t key, const json_value_t *value) {
    if (core_buf_len(out) > 1) core_buf_put_char(out, ',');
    core_buf_put_char(out, '"');
    core_buf_put_str(out, key);
    core_buf_put_str(out, core_str_from_cstr("\":"));
    return json_write(out, value);
}

bool press_form_merge(const press_form_looking *looking, press_form_command *command) {
    core_buf_t out;
    const json_value_t *sets = NULL;
    core_str_t given = core_buf_str(&looking->room->sets);
    if (given.len > 0 && json_parse(&looking->room->arena, given, NULL, &sets, NULL) != JSON_OK) return false;
    core_buf_start(&out, command->args, sizeof command->args);
    core_buf_put_char(&out, '{');
    for (size_t index = 0; index < json_len(looking->args); index++) {
        core_str_t key = json_key_at(looking->args, index);
        if (json_obj_get(sets, key) == NULL && !merge_put(&out, key, json_at(looking->args, index))) return false;
    }
    for (size_t index = 0; index < json_len(sets); index++) {
        if (!merge_put(&out, json_key_at(sets, index), json_at(sets, index))) return false;
    }
    core_buf_put_char(&out, '}');
    command->args_bytes = core_buf_len(&out) & UINT32_MAX;
    return !core_buf_overflow(&out);
}
