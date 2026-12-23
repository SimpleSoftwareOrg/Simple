#include <stddef.h>

#include "lib/view/rows/rows.h"

static bool rows_closed_covers(const rows_closed *closed, core_str_t read) {
    core_str_t tool = core_str_from_cstr(closed->tool);
    if (!core_str_starts_with(read, tool)) return false;
    if (closed->except != NULL && core_str_eq(read, core_str_from_cstr(closed->except))) return false;
    return read.len == tool.len || read.ptr[tool.len] == '.';
}

const char *rows_closed_why(const rows_closed *closed, uint32_t count, core_str_t read) {
    if (closed == NULL) return NULL;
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

const rows_source *rows_sources_fault(const rows_closed *closed, uint32_t closed_count, const rows_source *sources, uint32_t count) {
    if (sources == NULL) return NULL;
    for (uint32_t index = 0; index < count; index++) {
        const rows_source *source = &sources[index];
        if (source->read == NULL || !rows_table_sound(source->table) || rows_source_twice(sources, index)) return source;
        if (rows_closed_why(closed, closed_count, core_str_from_cstr(source->read)) != NULL) return source;
    }
    return NULL;
}
