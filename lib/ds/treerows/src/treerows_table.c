#include <string.h>

#include "lib/ds/treerows/src/treerows_internal.h"

enum { SEARCH_HALVES = 2 };

treerows_order treerows_compare(core_str_t left, core_str_t right) {
    size_t shared = left.len < right.len ? left.len : right.len;
    int order = shared == 0 ? 0 : memcmp(left.ptr, right.ptr, shared);
    if (order != 0) return order < 0 ? TREEROWS_BEFORE : TREEROWS_BEHIND;
    if (left.len == right.len) return TREEROWS_SAME;
    return left.len < right.len ? TREEROWS_BEFORE : TREEROWS_BEHIND;
}

core_str_t treerows_path_of(const treerows_base *table, uint32_t index) {
    const treerows_row *row = &table->rows[index];
    return (core_str_t){table->paths + row->path_at, row->path_length};
}

uint32_t treerows_seek(const treerows_base *table, core_str_t path) {
    uint32_t low = 0;
    uint32_t high = table->count;
    while (low < high) {
        uint32_t middle = low + (high - low) / SEARCH_HALVES;
        if (treerows_compare(treerows_path_of(table, middle), path) == TREEROWS_BEFORE) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    return low;
}

treerows_base treerows_changes(const treerows_overlay *overlay) {
    if (overlay == NULL) return (treerows_base){0};
    return (treerows_base){overlay->rows, overlay->paths, overlay->count, sizeof overlay->paths};
}

static treerows_order order_at(const treerows_base *base, const treerows_base *changes, const treerows_place *place) {
    if (place->overlay == changes->count) return TREEROWS_BEFORE;
    if (place->base == base->count) return TREEROWS_BEHIND;
    return treerows_compare(treerows_path_of(base, place->base), treerows_path_of(changes, place->overlay));
}

bool treerows_take(const treerows_view *view, treerows_place *place, treerows_entry *entry) {
    treerows_base changes = treerows_changes(view->overlay);
    while (place->base < view->base.count || place->overlay < changes.count) {
        treerows_order order = order_at(&view->base, &changes, place);
        const treerows_base *table = order == TREEROWS_BEFORE ? &view->base : &changes;
        uint32_t index = order == TREEROWS_BEFORE ? place->base : place->overlay;
        if (order != TREEROWS_BEHIND) place->base++;
        if (order != TREEROWS_BEFORE) place->overlay++;
        if (table->rows[index].mode == TREEROWS_GONE) continue;
        *entry = (treerows_entry){treerows_path_of(table, index), &table->rows[index]};
        return true;
    }
    return false;
}
