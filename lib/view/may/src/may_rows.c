#include "lib/view/may/src/may_internal.h"

static bool may_areas_there(const may_areas *areas) {
    return areas != NULL && areas->rows != NULL && areas->count <= MAY_AREAS_MAX;
}

const may_area *may_area_of(const may_areas *areas, uint16_t number) {
    if (number == 0 || !may_areas_there(areas)) return NULL;
    for (size_t index = 0; index < areas->count; index++) {
        if (areas->rows[index].number == number) return &areas->rows[index];
    }
    return NULL;
}

const may_area *may_area_named(const may_areas *areas, core_str_t name) {
    if (name.len == 0 || !may_areas_there(areas)) return NULL;
    for (size_t index = 0; index < areas->count; index++) {
        if (core_str_eq(core_str_from_cstr(areas->rows[index].name), name)) return &areas->rows[index];
    }
    return NULL;
}

const may_need *may_need_at(const may_needs *needs, size_t position) {
    size_t left = position;
    if (needs == NULL || needs->parts == NULL || needs->part_counts == NULL) return NULL;
    for (size_t part = 0; part < needs->part_count; part++) {
        size_t count = needs->part_counts[part];
        if (left < count) return needs->parts[part] == NULL ? NULL : &needs->parts[part][left];
        left -= count;
    }
    return NULL;
}

bool may_viewer_named(const may_needs *needs, core_str_t action) {
    if (needs->viewer == NULL) return false;
    for (size_t index = 0; index < needs->viewer_count; index++) {
        if (core_str_eq(core_str_from_cstr(needs->viewer[index]), action)) return true;
    }
    return false;
}

const may_need *may_need_of(const may_needs *needs, core_str_t action) {
    size_t position = 0;
    const may_need *need = may_need_at(needs, position);
    if (action.len == 0) return NULL;
    while (need != NULL) {
        if (core_str_eq(core_str_from_cstr(need->action), action)) return need;
        position++;
        need = may_need_at(needs, position);
    }
    return NULL;
}
