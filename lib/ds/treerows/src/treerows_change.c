#include <string.h>

#include "lib/ds/treerows/src/treerows_internal.h"

static bool part_ok(core_str_t part) {
    static const char itself[] = ".";
    static const char above[] = "..";
    return part.len != 0 && !core_str_eq(part, (core_str_t){itself, sizeof itself - 1u}) && !core_str_eq(part, (core_str_t){above, sizeof above - 1u});
}

bool treerows_path_ok(core_str_t path) {
    size_t start = 0;
    if (path.len == 0 || path.len > TREEROWS_PATH_MOST || memchr(path.ptr, '\0', path.len) != NULL) return false;
    for (size_t index = 0; index < path.len; index++) {
        if (path.ptr[index] != '/') continue;
        if (!part_ok((core_str_t){path.ptr + start, index - start})) return false;
        start = index + 1u;
    }
    return part_ok((core_str_t){path.ptr + start, path.len - start});
}

static bool row_ok(const treerows_row *row) {
    if (row->mode < TREEROWS_PLAIN || row->mode > TREEROWS_REPOSITORY) return false;
    return row->mode != TREEROWS_REPOSITORY || row->size == 0;
}

static bool file_above(const treerows_view *view, core_str_t path, size_t from) {
    for (size_t length = from; length < path.len; length++) {
        treerows_entry above;
        if (path.ptr[length] != '/') continue;
        if (treerows_find(view, (core_str_t){path.ptr, length}, &above) && above.row != NULL) return true;
    }
    return false;
}

static size_t shared_bytes(core_str_t left, core_str_t right) {
    size_t shared = 0;
    while (shared < left.len && shared < right.len && left.ptr[shared] == right.ptr[shared]) shared++;
    return shared;
}

static bool rows_ok(const treerows_base *base) {
    core_str_t before = {0};
    for (uint32_t index = 0; index < base->count; index++) {
        const treerows_row *row = &base->rows[index];
        core_str_t path;
        if (row->path_at > base->path_bytes || row->path_length > base->path_bytes - row->path_at) return false;
        path = treerows_path_of(base, index);
        if (!row_ok(row) || !treerows_path_ok(path) || treerows_compare(before, path) != TREEROWS_BEFORE) return false;
        before = path;
    }
    return true;
}

bool treerows_base_sound(const treerows_base *base) {
    treerows_view view = {.base = *base};
    core_str_t before = {0};
    if (base->count > TREEROWS_FILES || !rows_ok(base)) return false;
    for (uint32_t index = 0; index < base->count; index++) {
        core_str_t path = treerows_path_of(base, index);
        if (file_above(&view, path, shared_bytes(before, path))) return false;
        before = path;
    }
    return true;
}

bool treerows_view_sound(const treerows_view *view) {
    treerows_base changes = treerows_changes(view->overlay);
    for (uint32_t index = 0; index < changes.count; index++) {
        core_str_t path = treerows_path_of(&changes, index);
        if (changes.rows[index].mode == TREEROWS_GONE) continue;
        if (treerows_has_below(view, path) || file_above(view, path, 0)) return false;
    }
    return true;
}

static void put_path(treerows_overlay *overlay, core_str_t path, treerows_row *row) {
    row->path_at = overlay->count * TREEROWS_PATH_ROOM;
    row->path_length = 0;
    for (size_t index = 0; index < path.len; index++) {
        overlay->paths[row->path_at + index] = path.ptr[index];
        row->path_length++;
    }
}

treerows_answer treerows_set(treerows_overlay *overlay, core_str_t path, const treerows_row *row) {
    treerows_base changes = treerows_changes(overlay);
    treerows_row kept = *row;
    uint32_t index = treerows_seek(&changes, path);
    treerows_row *place = &overlay->rows[index];
    if (!treerows_path_ok(path)) return TREEROWS_BAD_PATH;
    if (row->mode != TREEROWS_GONE && !row_ok(row)) return TREEROWS_BAD_ROW;
    if (index < overlay->count && core_str_eq(treerows_path_of(&changes, index), path)) {
        kept.path_at = place->path_at;
        kept.path_length = place->path_length;
        *place = kept;
        return TREEROWS_SET;
    }
    if (overlay->count == TREEROWS_CHANGES) return TREEROWS_FULL;
    put_path(overlay, path, &kept);
    memmove(place + 1, place, (overlay->count - index) * sizeof *place);
    *place = kept;
    overlay->count++;
    return TREEROWS_SET;
}
