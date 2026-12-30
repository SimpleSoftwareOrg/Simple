#include <stddef.h>

#include "lib/view/face/src/face_internal.h"

enum { READ_BYTES = 2 * FACE_WORD_BYTES };

static bool face_read_sound(const char *read) {
    core_str_t text = core_str_from_cstr(read);
    size_t dot = core_str_find(text, core_str_from_cstr("."));
    return dot != CORE_NPOS && dot > 0 && dot + 1 < text.len && text.len <= READ_BYTES;
}

static bool face_never_bare(const face_look *look) {
    bool moves = look->way != 0 || look->first_module != NULL || look->follow_count > 0 || look->drop_count > 0;
    return !moves && look->thing == NULL && look->argument_count == 0 && look->start == FACE_ASKED && !look->text_safe;
}

static bool face_kinds_there(const uint16_t *kinds, uint32_t count) {
    if (kinds == NULL) return count == 0;
    for (uint32_t index = 0; index < count; index++) {
        if (kinds[index] == 0) return false;
    }
    return true;
}

static bool face_followed(const face_look *look, uint16_t kind) {
    for (uint32_t index = 0; index < look->follow_count; index++) {
        if (look->follow[index] == kind) return true;
    }
    return false;
}

static bool face_kinds_sound(const face_look *look) {
    if (!face_kinds_there(look->follow, look->follow_count) || !face_kinds_there(look->drop, look->drop_count)) return false;
    for (uint32_t index = 0; index < look->drop_count; index++) {
        if (face_followed(look, look->drop[index])) return false;
    }
    return true;
}

static bool face_way_sound(const face_look *look) {
    bool chained = look->first_module != NULL || look->follow_count > 0 || look->drop_count > 0 || look->start != FACE_ASKED;
    if (look->way == FACE_COLLECT) return !chained;
    return look->way == FACE_CHAIN && face_name_sound(look->first_module) && look->start <= FACE_REQUEST && face_kinds_sound(look);
}

static face_fault face_arguments_check(const face_look *look) {
    if (look->arguments == NULL && look->argument_count > 0) return FACE_ARGUMENT_BROKEN;
    for (uint32_t index = 0; index < look->argument_count; index++) {
        face_fault fault = face_argument_check(&look->arguments[index]);
        if (fault != FACE_SOUND) return fault;
        for (uint32_t other = 0; other < index; other++) {
            if (face_same(look->arguments[other].name, look->arguments[index].name)) return FACE_ARGUMENT_BROKEN;
        }
    }
    return FACE_SOUND;
}

static face_fault face_never_check(const face_look *look) {
    if (!face_line_sound(look->reason, FACE_REASON_BYTES)) return FACE_LOOK_REASON;
    return face_never_bare(look) ? FACE_SOUND : FACE_LOOK_BROKEN;
}

static bool face_thing_sound(const face_look *look) {
    return look->thing == NULL ? look->text_safe : rows_table_told(look->thing);
}

static face_fault face_open_check(const face_look *look) {
    if (look->reason != NULL) return FACE_LOOK_REASON;
    if (!face_way_sound(look)) return FACE_LOOK_BROKEN;
    return face_thing_sound(look) ? face_arguments_check(look) : FACE_LOOK_THING;
}

face_fault face_look_check(const face_look *look) {
    if (look == NULL || !face_read_sound(look->read)) return FACE_LOOK_BROKEN;
    if (look->class < FACE_QUIET || look->class > FACE_NEVER) return FACE_LOOK_BROKEN;
    return look->class == FACE_NEVER ? face_never_check(look) : face_open_check(look);
}
