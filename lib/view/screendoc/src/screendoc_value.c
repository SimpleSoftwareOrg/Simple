#include "lib/view/screendoc/src/screendoc_internal.h"

bool screendoc_only(screendoc_judge *judge, screendoc_where where, const json_value_t *value, screendoc_names names) {
    if (json_type(value) != JSON_OBJECT) {
        screendoc_refuse(judge, where, &(screendoc_reason){.before = "must be an object with ", .after = "", .names = names});
        return false;
    }
    for (size_t index = 0; index < json_len(value); index++) {
        core_str_t key = json_key_at(value, index);
        if (screendoc_names_have(&names, key)) continue;
        screendoc_refuse(judge, where, &(screendoc_reason){.before = "", .given = key, .after = " is not known. Possible: ", .names = names});
    }
    return true;
}

core_str_t screendoc_text(const json_value_t *value) {
    core_str_t text = {0};
    return json_get_str(value, &text) ? text : (core_str_t){0};
}

const json_value_t *screendoc_get(const json_value_t *value, const char *key) {
    return json_obj_get(value, core_str_from_cstr(key));
}

bool screendoc_within(const json_value_t *value, int32_t least, int32_t most) {
    int64_t number = 0;
    return json_get_i64(value, &number) && number >= least && number <= most;
}

bool screendoc_is(const json_value_t *part, const char *component) {
    return core_str_eq(screendoc_text(screendoc_get(part, "component")), core_str_from_cstr(component));
}

static bool value_letter(unsigned char letter) {
    return letter >= 'a' && letter <= 'z';
}

static bool value_follows(unsigned char letter, unsigned char before) {
    if (letter == '_') return before != '_';
    return value_letter(letter) || (letter >= '0' && letter <= '9');
}

bool screendoc_name_sound(core_str_t name, size_t most) {
    if (name.len == 0 || name.len > most || !value_letter((unsigned char)name.ptr[0])) return false;
    for (size_t index = 1; index < name.len; index++) {
        if (!value_follows((unsigned char)name.ptr[index], (unsigned char)name.ptr[index - 1])) return false;
    }
    return name.ptr[name.len - 1] != '_';
}
