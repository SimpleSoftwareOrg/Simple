#include <stddef.h>

#include "lib/view/rows/rows.h"
#include "lib/view/rows/src/rows_internal.h"

static const char rows_closed_broken[] = "the list of closed reads is not sound.";

static bool rows_read_sound(core_str_t read) {
    core_str_t part;
    core_str_t left = read;
    bool more = true;
    while (more) {
        more = core_str_split_once(left, core_str_from_cstr("."), &part, &left);
        if (!rows_name_sound(part)) return false;
    }
    return true;
}

static bool rows_closed_covers(const rows_closed *closed, core_str_t read) {
    core_str_t tool = core_str_from_cstr(closed->tool);
    if (!core_str_starts_with(read, tool)) return false;
    if (closed->except != NULL && core_str_eq(read, core_str_from_cstr(closed->except))) return false;
    return read.len == tool.len || read.ptr[tool.len] == '.';
}

static bool rows_closed_sound(const rows_closed *closed) {
    core_str_t tool = core_str_from_cstr(closed->tool);
    core_str_t except = core_str_from_cstr(closed->except);
    if (!rows_name_sound(tool) || core_str_from_cstr(closed->why).len == 0) return false;
    if (closed->except == NULL) return true;
    return rows_read_sound(except) && core_str_starts_with(except, tool) && except.len > tool.len && except.ptr[tool.len] == '.';
}

static bool rows_closed_fault(const rows_closed *closed, uint32_t count, uint32_t *place) {
    for (*place = 0; *place < count; (*place)++) {
        if (closed == NULL || !rows_closed_sound(&closed[*place])) return true;
    }
    return false;
}

const char *rows_closed_why(const rows_closed *closed, uint32_t count, core_str_t read) {
    uint32_t place = 0;
    if (rows_closed_fault(closed, count, &place)) return rows_closed_broken;
    for (uint32_t index = 0; index < count; index++) {
        if (rows_closed_covers(&closed[index], read)) return closed[index].why;
    }
    return NULL;
}

static bool rows_source_twice(const rows_source *sources, uint32_t position) {
    core_str_t read = core_str_from_cstr(sources[position].read);
    for (uint32_t index = 0; index < position; index++) {
        if (core_str_eq(read, core_str_from_cstr(sources[index].read))) return true;
    }
    return false;
}

static bool rows_source_good(const rows_sources *all, uint32_t position) {
    const rows_source *source;
    if (all->sources == NULL) return false;
    source = &all->sources[position];
    if (!rows_read_sound(core_str_from_cstr(source->read)) || !rows_table_sound(source->table)) return false;
    if (rows_closed_why(all->closed, all->closed_count, core_str_from_cstr(source->read)) != NULL) return false;
    return !rows_source_twice(all->sources, position);
}

rows_sources_rc rows_sources_check(const rows_sources *all, uint32_t *place) {
    if (all == NULL || place == NULL || rows_closed_fault(all->closed, all->closed_count, place)) return ROWS_SOURCES_CLOSED_LIST;
    for (uint32_t index = 0; index < all->source_count; index++) {
        *place = index;
        if (!rows_source_good(all, index)) return ROWS_SOURCES_SOURCE;
    }
    *place = 0;
    return ROWS_SOURCES_SOUND;
}
