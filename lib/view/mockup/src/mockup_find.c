#include "lib/view/mockup/src/mockup_internal.h"

enum { FIND_SHOWN_MAX = 64, FIND_FIRST_READABLE = 0x20, FIND_LAST_READABLE = 0x7E };

core_str_t mockup_str(const char *text) {
    return core_str_from_cstr(text);
}

bool mockup_is(core_str_t text, const char *other) {
    return core_str_eq(text, mockup_str(other));
}

core_str_t mockup_text(const json_value_t *value) {
    core_str_t text = {0};
    return json_get_str(value, &text) ? text : (core_str_t){0};
}

core_str_t mockup_member(const json_value_t *object, const char *key) {
    return mockup_text(json_obj_get(object, mockup_str(key)));
}

static bool find_is_letter(char sign) {
    unsigned char byte = (unsigned char)sign;
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || byte == '_';
}

bool mockup_sound(core_str_t name, size_t most) {
    if (name.len == 0 || name.len > most || !find_is_letter(name.ptr[0])) return false;
    for (size_t index = 1; index < name.len; index++) {
        char sign = name.ptr[index];
        unsigned char byte = (unsigned char)sign;
        if (!find_is_letter(sign) && !(byte >= '0' && byte <= '9')) return false;
    }
    return true;
}

static void find_show(core_buf_t *fault, core_str_t name) {
    for (size_t index = 0; index < name.len && index < FIND_SHOWN_MAX; index++) {
        char sign = name.ptr[index];
        unsigned char byte = (unsigned char)sign;
        if (byte >= FIND_FIRST_READABLE && byte <= FIND_LAST_READABLE) {
            core_buf_put_char(fault, sign);
        } else {
            core_buf_put_char(fault, '?');
        }
    }
}

bool mockup_refuse(mockup_work *work, core_str_t subject, const char *reason) {
    if (work->fault == NULL || core_buf_len(work->fault) > 0) return false;
    find_show(work->fault, work->file);
    core_buf_put_str(work->fault, mockup_str(": "));
    find_show(work->fault, work->part);
    if (work->part.len > 0) core_buf_put_str(work->fault, mockup_str(": "));
    find_show(work->fault, subject);
    if (subject.len > 0) core_buf_put_char(work->fault, ' ');
    core_buf_put_str(work->fault, mockup_str(reason));
    return false;
}

uint32_t mockup_component_row(core_str_t name) {
    for (uint32_t row = 1; row < mockup_component_count; row++) {
        if (mockup_is(name, mockup_components[row].name)) return row;
    }
    return mockup_component_count;
}

static uint32_t find_kind(const mockup_component *component, core_str_t place) {
    for (uint32_t row = component->first; row < component->first + component->count; row++) {
        if (mockup_is(place, mockup_places[row].name)) return mockup_places[row].kind;
    }
    return 0;
}

uint32_t mockup_kind_at(uint32_t component, core_str_t place) {
    uint32_t kind = find_kind(&mockup_components[component], place);
    return kind != 0 ? kind : find_kind(&mockup_components[0], place);
}

static bool find_starts(core_str_t name, core_str_t place, const char *mark) {
    if (!core_str_starts_with(name, place)) return false;
    return core_str_starts_with((core_str_t){.ptr = name.ptr + place.len, .len = name.len - place.len}, mockup_str(mark));
}

static bool find_inside(const mockup_component *component, core_str_t place, const char *mark) {
    for (uint32_t row = component->first; row < component->first + component->count; row++) {
        if (find_starts(mockup_str(mockup_places[row].name), place, mark)) return true;
    }
    return false;
}

bool mockup_inside(uint32_t component, core_str_t place, const char *mark) {
    return find_inside(&mockup_components[component], place, mark) || find_inside(&mockup_components[0], place, mark);
}

bool mockup_known_catalog(core_str_t name) {
    for (uint32_t row = 0; row < mockup_catalog_count; row++) {
        if (mockup_is(name, mockup_catalogs[row])) return true;
    }
    return false;
}

static uint32_t find_effect(core_str_t name) {
    uint32_t effect = 0;
    for (uint32_t row = 0; row < mockup_function_count; row++) {
        if (mockup_is(name, mockup_functions[row].name) && mockup_functions[row].effect > effect) effect = mockup_functions[row].effect;
    }
    return effect;
}

bool mockup_computes(core_str_t name) {
    return mockup_is(name, "@index") || find_effect(name) == MOCKUP_COMPUTES;
}

bool mockup_acts(core_str_t name) {
    uint32_t effect = find_effect(name);
    return effect == MOCKUP_COMPUTES || effect == MOCKUP_OPENS;
}
