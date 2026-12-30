#include <stddef.h>

#include "lib/fmt/jdom/jdom.h"
#include "lib/view/face/src/face_internal.h"

static bool face_choices_sound(const face_argument *argument) {
    if (argument->choices == NULL || argument->choice_count == 0 || argument->choice_count > FACE_CHOICES_MAX) return false;
    for (uint32_t index = 0; index < argument->choice_count; index++) {
        if (!face_line_sound(argument->choices[index], FACE_SHOWN_BYTES)) return false;
        for (uint32_t other = 0; other < index; other++) {
            if (face_same(argument->choices[other], argument->choices[index])) return false;
        }
    }
    return true;
}

static bool face_worded(const face_argument *argument) {
    return argument->kind == FACE_ARGUMENT_WORDS || argument->kind == FACE_ARGUMENT_PICK;
}

static bool face_range_sound(const face_argument *argument) {
    if (argument->kind == FACE_ARGUMENT_NUMBER) return argument->least <= argument->most;
    return argument->least == 0 && argument->most == 0;
}

static bool face_listed_sound(const face_argument *argument) {
    if (argument->kind == FACE_ARGUMENT_CHOICE) return face_choices_sound(argument);
    return argument->choices == NULL && argument->choice_count == 0;
}

face_fault face_argument_check(const face_argument *argument) {
    if (!face_name_sound(argument->name) || argument->kind > FACE_ARGUMENT_PLACE) return FACE_ARGUMENT_BROKEN;
    if (face_worded(argument) != (argument->byte_limit > 0)) return FACE_ARGUMENT_BROKEN;
    return face_range_sound(argument) && face_listed_sound(argument) ? FACE_SOUND : FACE_ARGUMENT_BROKEN;
}

static const json_value_t *face_member(const json_value_t *object, const char *name) {
    return json_obj_get(object, core_str_from_cstr(name));
}

static bool face_listed(const json_value_t *list, core_str_t name) {
    core_str_t given = {0};
    for (size_t index = 0; index < json_len(list); index++) {
        if (json_get_str(json_at(list, index), &given) && core_str_eq(given, name)) return true;
    }
    return false;
}

static bool face_choices_fit(const face_argument *argument, const json_value_t *property) {
    static const char *const switches[] = {"true", "false"};
    const json_value_t *list = face_member(property, "enum");
    core_str_t type = {0};
    if (argument->kind != FACE_ARGUMENT_CHOICE) return list == NULL;
    bool either = list == NULL && json_get_str(face_member(property, "type"), &type) && core_str_eq(type, core_str_from_cstr("boolean"));
    if (argument->choice_count != (either ? sizeof switches / sizeof switches[0] : json_len(list))) return false;
    for (uint32_t index = 0; index < argument->choice_count; index++) {
        const char *choice = argument->choices[index];
        bool there = either ? face_same(choice, switches[0]) || face_same(choice, switches[1]) : face_listed(list, core_str_from_cstr(choice));
        if (!there) return false;
    }
    return true;
}

static bool face_limit_fits(const json_value_t *property, const char *name, int64_t own) {
    const json_value_t *limit = face_member(property, name);
    int64_t given = 0;
    return limit == NULL || (json_get_i64(limit, &given) && given == own);
}

static bool face_limits_fit(const face_argument *argument, const json_value_t *property) {
    if (face_worded(argument)) return face_limit_fits(property, "maxLength", argument->byte_limit);
    if (argument->kind != FACE_ARGUMENT_NUMBER) return true;
    return face_limit_fits(property, "minimum", argument->least) && face_limit_fits(property, "maximum", argument->most);
}

static face_fault face_argument_fits(const face_argument *argument, const json_value_t *schema) {
    const json_value_t *property = face_member(face_member(schema, "properties"), argument->name);
    if (property == NULL) return FACE_ARGUMENT_STRANGE;
    if (face_listed(face_member(schema, "required"), core_str_from_cstr(argument->name)) != argument->required) return FACE_ARGUMENT_DIFFERS;
    return face_choices_fit(argument, property) && face_limits_fit(argument, property) ? FACE_SOUND : FACE_ARGUMENT_DIFFERS;
}

static bool face_argument_named(const face_look *look, core_str_t name) {
    for (uint32_t index = 0; index < look->argument_count; index++) {
        if (core_str_eq(core_str_from_cstr(look->arguments[index].name), name)) return true;
    }
    return false;
}

static face_fault face_schema_fits(const face_look *look, const json_value_t *schema) {
    const json_value_t *required = face_member(schema, "required");
    core_str_t name = {0};
    for (uint32_t index = 0; index < look->argument_count; index++) {
        face_fault fault = face_argument_fits(&look->arguments[index], schema);
        if (fault != FACE_SOUND) return fault;
    }
    for (size_t index = 0; index < json_len(required); index++) {
        if (!json_get_str(json_at(required, index), &name) || !face_argument_named(look, name)) return FACE_ARGUMENT_MISSING;
    }
    return FACE_SOUND;
}

face_fault face_schema_check(const face_look *look, const char *schema, core_arena_t *arena) {
    const json_limits_t limits = json_limits_default();
    const json_value_t *root = NULL;
    size_t mark = core_arena_mark(arena);
    size_t offset = 0;
    face_fault fault = FACE_SCHEMA_BROKEN;
    if (json_parse(arena, core_str_from_cstr(schema), &limits, (json_output_t){&root, &offset}) == JSON_OK && json_type(root) == JSON_OBJECT) {
        fault = face_schema_fits(look, root);
    }
    return core_arena_reset_to(arena, mark) ? fault : FACE_SCHEMA_BROKEN;
}
