#include <stddef.h>

#include "lib/view/face/src/face_internal.h"

static uint32_t face_source_place(const face_source *sources, uint32_t count, const char *name) {
    uint32_t place = 0;
    while (place < count && !face_same(sources[place].name, name)) place++;
    return place;
}

static bool face_look_takes(const face_look *look, const char *argument) {
    for (uint32_t index = 0; index < look->argument_count; index++) {
        if (face_same(look->arguments[index].name, argument)) return true;
    }
    return false;
}

static bool face_from_twice(const face_source *source, uint32_t place) {
    for (uint32_t index = 0; index < place; index++) {
        if (face_same(source->from[index].argument, source->from[place].argument)) return true;
    }
    return false;
}

static face_fault face_from_check(const face_source *sources, uint32_t count, uint32_t own, const face_from *from) {
    uint32_t place = face_source_place(sources, count, from->source);
    if (place == count) return FACE_SOURCE_UNKNOWN;
    if (place >= own) return FACE_SOURCE_LATER;
    if (sources[place].extra) return FACE_SOURCE_BROKEN;
    if (!face_look_takes(sources[own].look, from->argument)) return FACE_ARGUMENT_STRANGE;
    const rows_table *thing = sources[place].look->thing;
    return rows_table_column(thing, thing->shape, core_str_from_cstr(from->column)) == NULL ? FACE_SOURCE_COLUMN : FACE_SOUND;
}

const rows_field *face_column_named(const rows_table *thing, core_str_t path) {
    core_str_t left = path;
    core_str_t first = {0};
    core_str_t rest = {0};
    uint32_t shape = 0;
    if (thing == NULL) return NULL;
    shape = thing->shape;
    while (core_str_split_once(left, core_str_from_cstr("/"), &first, &rest)) {
        const rows_list *list = rows_table_list(thing, shape, first);
        if (list == NULL) return NULL;
        shape = list->shape;
        left = rest;
    }
    return rows_table_column(thing, shape, left);
}

static face_fault face_also_check(const face_source *source) {
    if (source->also == NULL && source->also_count > 0) return FACE_SOURCE_BROKEN;
    for (uint32_t index = 0; index < source->also_count; index++) {
        if (face_column_named(source->look->thing, core_str_from_cstr(source->also[index])) == NULL) return FACE_SOURCE_COLUMN;
    }
    return FACE_SOUND;
}

static bool face_source_placed(const face_source *source, uint32_t own) {
    return (source->from != NULL || source->from_count == 0) && !(source->extra && own == 0);
}

static face_fault face_source_own(const face_source *sources, uint32_t own) {
    const face_source *source = &sources[own];
    if (!face_name_sound(source->name) || face_source_place(sources, own, source->name) != own) return FACE_SOURCE_BROKEN;
    if (face_look_check(source->look) != FACE_SOUND || source->look->thing == NULL) return FACE_SOURCE_BROKEN;
    if (!face_source_placed(source, own)) return FACE_SOURCE_BROKEN;
    if (source->only && !rows_table_ids(source->look->thing, source->look->thing->shape)) return FACE_SOURCE_ONLY;
    return face_also_check(source);
}

static bool face_given_twice(const face_source *source, uint32_t place) {
    const char *argument = source->given[place].argument;
    for (uint32_t index = 0; index < place; index++) {
        if (face_same(source->given[index].argument, argument)) return true;
    }
    for (uint32_t index = 0; index < source->from_count; index++) {
        if (face_same(source->from[index].argument, argument)) return true;
    }
    return false;
}

static bool face_given_whole(const face_given *given) {
    if (given->fixed != NULL) return given->parameter == NULL && given->fixed[0] != '\0';
    return face_name_sound(given->parameter);
}

static face_fault face_given_check(const face_source *source) {
    if (source->given == NULL && source->given_count > 0) return FACE_SOURCE_BROKEN;
    for (uint32_t index = 0; index < source->given_count; index++) {
        if (!face_look_takes(source->look, source->given[index].argument)) return FACE_ARGUMENT_STRANGE;
        if (!face_given_whole(&source->given[index]) || face_given_twice(source, index)) return FACE_SOURCE_BROKEN;
    }
    return FACE_SOUND;
}

static face_fault face_froms_check(const face_source *sources, uint32_t count, uint32_t own) {
    for (uint32_t index = 0; index < sources[own].from_count; index++) {
        face_fault fault = face_from_check(sources, count, own, &sources[own].from[index]);
        if (fault != FACE_SOUND) return fault;
        if (face_from_twice(&sources[own], index)) return FACE_SOURCE_BROKEN;
    }
    return face_given_check(&sources[own]);
}

face_fault face_sources_check(const face_source *sources, uint32_t count, const char **name) {
    if (name == NULL || (sources == NULL && count > 0) || count > FACE_SOURCES_MAX) return FACE_SOURCE_BROKEN;
    for (uint32_t own = 0; own < count; own++) {
        face_fault fault = face_source_own(sources, own);
        *name = sources[own].name;
        if (fault == FACE_SOUND) fault = face_froms_check(sources, count, own);
        if (fault != FACE_SOUND) return fault;
    }
    *name = NULL;
    return FACE_SOUND;
}
