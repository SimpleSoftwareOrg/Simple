#include <string.h>

#include "lib/ds/shwrite/src/shwrite_internal.h"

shwrite_change *shwrite_find_change(shwrite_list *list, core_str_t path) {
    for (size_t index = 0; index < list->count; index++) {
        if (core_str_eq(list->changes[index].path, path)) return &list->changes[index];
    }
    return NULL;
}

static shwrite_change *store_slot(shwrite_list *list, shwrite_kind kind, core_str_t path) {
    char *slot = list->paths[list->count];
    shwrite_change *change = &list->changes[list->count];
    if (path.len != 0) memcpy(slot, path.ptr, path.len);
    change->kind = kind;
    change->mode = TREEROWS_PLAIN;
    change->path = (core_str_t){slot, path.len};
    change->content = (core_str_t){NULL, 0};
    list->count++;
    return change;
}

shwrite_change *shwrite_add(shwrite_work *work, shwrite_kind kind, core_str_t path) {
    if (shwrite_find_change(work->list, path) != NULL) {
        (void)shwrite_refuse_path(work, path, " stands twice");
        return NULL;
    }
    if (work->list->count == SHWRITE_CHANGES) {
        (void)shwrite_refuse(work, "more than 512 files");
        return NULL;
    }
    if (path.len == 0 || path.len > TREEROWS_PATH_MOST) {
        (void)shwrite_refuse_path(work, path, " is no path");
        return NULL;
    }
    return store_slot(work->list, kind, path);
}

static bool refuse_parent_file(shwrite_work *work, core_str_t path, core_str_t parent) {
    shwrite_say_begin(work);
    shwrite_say_str(work, path);
    shwrite_say_put(work, ": ");
    shwrite_say_str(work, parent);
    shwrite_say_put(work, " is a file");
    shwrite_say_end(work);
    work->said->exit_code = 1;
    work->answer = SHWRITE_REFUSED;
    return false;
}

static bool check_parent(shwrite_work *work, core_str_t path, core_str_t parent) {
    const shwrite_change *listed = shwrite_find_change(work->list, parent);
    if (listed != NULL && listed->kind == SHWRITE_FILE) return refuse_parent_file(work, path, parent);
    if (listed != NULL && listed->kind == SHWRITE_GONE) return true;
    treerows_entry entry = {0};
    int found = shwrite_look(work, parent, &entry);
    if (found == SHWRITE_LOOK_FILE) return refuse_parent_file(work, path, parent);
    if (found == SHWRITE_LOOK_LINK || found == SHWRITE_LOOK_REPO) {
        return shwrite_other_path(work, path, " leads through a link or another repository");
    }
    return true;
}

static bool check_change(shwrite_work *work, const shwrite_change *change) {
    if (change->kind == SHWRITE_GONE) return true;
    treerows_entry entry = {0};
    int found = shwrite_look(work, change->path, &entry);
    if (found == SHWRITE_LOOK_FOLDER && change->kind != SHWRITE_FOLDER) {
        return shwrite_refuse_path(work, change->path, " is a folder");
    }
    if (found == SHWRITE_LOOK_LINK || found == SHWRITE_LOOK_REPO) {
        return shwrite_other_path(work, change->path, " leads through a link or another repository");
    }
    for (size_t pos = 0; pos < change->path.len; pos++) {
        if (change->path.ptr[pos] != '/') continue;
        if (!check_parent(work, change->path, (core_str_t){change->path.ptr, pos})) return false;
    }
    return true;
}

bool shwrite_settle(shwrite_work *work) {
    if (core_buf_overflow(&work->list->made)) return shwrite_refuse(work, "more than 16 MiB");
    for (size_t index = 0; index < work->list->count; index++) {
        if (!check_change(work, &work->list->changes[index])) return false;
    }
    return true;
}

core_str_t shwrite_made_from(const shwrite_list *list, size_t start) {
    core_str_t all = core_buf_str(&list->made);
    return (core_str_t){all.ptr + start, all.len - start};
}
