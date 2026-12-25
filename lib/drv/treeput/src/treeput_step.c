#include <errno.h>
#include <string.h>

#include "lib/drv/treeput/src/treeput_parts.h"

typedef treeput_rc (*treeput_act)(treeput *folder);

static const char treeput_new[] = "new";

static int treeput_make_new(treeput *folder, const treerows_row *row, core_str_t bytes) {
    const treeput_config *config = &folder->config;
    const treeput_place fresh = treeput_outer(folder, treeput_new);
    if (row->mode == TREEROWS_LINK) return config->sys->link(config->sys_context, &fresh, folder->target);
    return config->sys->write(config->sys_context, &fresh, bytes, row->mode == TREEROWS_EXECUTABLE);
}

static bool treeput_keep_target(treeput *folder, core_str_t bytes) {
    if (bytes.len == 0 || bytes.len >= sizeof folder->target || memchr(bytes.ptr, '\0', bytes.len) != NULL) return false;
    memcpy(folder->target, bytes.ptr, bytes.len);
    folder->target[bytes.len] = '\0';
    return true;
}

treeput_rc treeput_replace(treeput *folder, const treeput_place *place, const treerows_row *row, core_str_t bytes) {
    const treeput_config *config = &folder->config;
    const treeput_place fresh = treeput_outer(folder, treeput_new);
    int answer;
    if (row->mode == TREEROWS_LINK && !treeput_keep_target(folder, bytes)) return TREEPUT_NOT_GIVEN;
    answer = treeput_make_new(folder, row, bytes);
    if (answer == -EEXIST) {
        const treeput_rc cleared = treeput_put_away(folder, &fresh);
        if (cleared != TREEPUT_OK) return cleared;
        answer = treeput_make_new(folder, row, bytes);
    }
    if (answer >= 0) answer = config->sys->move(config->sys_context, &fresh, place);
    return treeput_code(answer);
}

static int treeput_compare(const treerows_entry *left, const treerows_entry *right) {
    const size_t shorter = left->name.len < right->name.len ? left->name.len : right->name.len;
    int order;
    if (left->row == NULL || right->row == NULL) return left->row == NULL ? 1 : -1;
    order = memcmp(left->name.ptr, right->name.ptr, shorter);
    if (order != 0 || left->name.len == right->name.len) return order;
    return left->name.len < right->name.len ? -1 : 1;
}

static void treeput_fetch(const treerows_view *view, treerows_cursor *cursor, treerows_entry *entry) {
    if (!treerows_next(view, cursor, entry)) *entry = (treerows_entry){.row = NULL};
}

static bool treeput_next(treeput_walk *walk) {
    if (walk->order <= 0) treeput_fetch(&walk->held, &walk->held_cursor, &walk->before);
    if (walk->order >= 0) treeput_fetch(&walk->wanted, &walk->wanted_cursor, &walk->after);
    if (walk->before.row == NULL && walk->after.row == NULL) return false;
    walk->order = treeput_compare(&walk->before, &walk->after);
    return true;
}

static bool treeput_same(const treerows_row *left, const treerows_row *right) {
    return left->mode == right->mode && left->size == right->size && memcmp(left->content, right->content, sizeof left->content) == 0;
}

static bool treeput_must_go(const treeput_walk *walk) {
    if (walk->order != 0) return walk->order < 0;
    return (walk->before.row->mode == TREEROWS_REPOSITORY) != (walk->after.row->mode == TREEROWS_REPOSITORY);
}

static treeput_rc treeput_remove_empty(treeput *folder, core_str_t path) {
    const treeput_config *config = &folder->config;
    treeput_rc result = TREEPUT_OK;
    for (core_str_t above = treeput_folder_of(path); above.len != 0 && result == TREEPUT_OK; above = treeput_folder_of(above)) {
        treerows_entry entry;
        treeput_place place;
        int answer;
        if (treerows_find(&folder->walk.wanted, above, &entry) && entry.row == NULL) return TREEPUT_OK;
        result = treeput_find_place(folder, above, false, &place);
        if (result != TREEPUT_OK) return result;
        answer = config->sys->remove(config->sys_context, &place, true);
        if (answer == -ENOTEMPTY || answer == -EEXIST) return TREEPUT_OK;
        result = treeput_code(answer);
    }
    return result;
}

static treeput_rc treeput_drop(treeput *folder) {
    const treeput_config *config = &folder->config;
    const treerows_entry *entry = &folder->walk.before;
    treeput_place place;
    treeput_rc result;
    if (!treeput_must_go(&folder->walk)) return TREEPUT_OK;
    result = treeput_find_place(folder, entry->name, false, &place);
    if (result != TREEPUT_OK) return result;
    if (entry->row->mode == TREEROWS_REPOSITORY) {
        result = treeput_put_away(folder, &place);
    } else {
        result = treeput_code(config->sys->remove(config->sys_context, &place, false));
        folder->report.removed++;
    }
    return result == TREEPUT_OK ? treeput_remove_empty(folder, entry->name) : result;
}

static treeput_rc treeput_lay(treeput *folder) {
    const treeput_source *source = &folder->config.source;
    const treeput_walk *walk = &folder->walk;
    const treerows_row *row = walk->after.row;
    core_str_t bytes = {NULL, 0};
    treeput_place place;
    treeput_rc result;
    if (walk->order < 0 || (walk->order == 0 && treeput_same(walk->before.row, row))) return TREEPUT_OK;
    result = treeput_find_place(folder, walk->after.name, true, &place);
    if (result != TREEPUT_OK) return result;
    if (row->mode == TREEROWS_REPOSITORY) return source->repository(source->context, &place, &walk->after) ? TREEPUT_OK : TREEPUT_NOT_GIVEN;
    if (!source->bytes(source->context, row, &bytes) || bytes.len != row->size) return TREEPUT_NOT_GIVEN;
    folder->report.written++;
    return treeput_replace(folder, &place, row, bytes);
}

static treeput_rc treeput_each(treeput *folder, treeput_act act) {
    treeput_walk *walk = &folder->walk;
    treeput_rc result = TREEPUT_OK;
    walk->order = 0;
    walk->held_cursor.length = 0;
    walk->wanted_cursor.length = 0;
    while (result == TREEPUT_OK && treeput_next(walk)) result = act(folder);
    return result;
}

treeput_rc treeput_step(treeput *folder, const treerows_view *held, const treerows_view *wanted) {
    treeput_rc result = treeput_enter(folder);
    folder->walk.held = *held;
    folder->walk.wanted = *wanted;
    if (result == TREEPUT_OK) result = treeput_each(folder, treeput_drop);
    if (result == TREEPUT_OK) result = treeput_each(folder, treeput_lay);
    treeput_leave(folder);
    return result;
}
