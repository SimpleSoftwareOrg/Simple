#include <string.h>

#include "lib/ds/shwrite/src/shwrite_internal.h"

void shwrite_walk_begin(shwrite_work *work, core_str_t folder) {
    shwrite_walk *walk = &work->list->walk;
    walk->root = folder.len;
    walk->length = folder.len;
    walk->row = NULL;
    walk->cursor.length = 0;
    if (folder.len != 0) memcpy(walk->path, folder.ptr, folder.len);
}

static bool step_into(shwrite_walk *walk, core_str_t name) {
    size_t slash = walk->length == 0 ? 0 : 1;
    if (name.len > TREEROWS_PATH_MOST - slash) return false;
    if (walk->length > TREEROWS_PATH_MOST - slash - name.len) return false;
    if (slash != 0) walk->path[walk->length] = '/';
    if (name.len != 0) memcpy(walk->path + walk->length + slash, name.ptr, name.len);
    walk->length += slash + name.len;
    return true;
}

static void climb(shwrite_walk *walk) {
    size_t whole = walk->length;
    while (walk->length > walk->root && walk->path[walk->length - 1u] != '/') walk->length--;
    walk->cursor.length = whole - walk->length;
    memcpy(walk->cursor.last, walk->path + walk->length, walk->cursor.length);
    if (walk->length > walk->root) walk->length--;
}

bool shwrite_walk_next(shwrite_work *work) {
    shwrite_walk *walk = &work->list->walk;
    const treerows_port *tree = work->call->tree;
    treerows_entry entry = {0};
    if (walk->row != NULL) climb(walk);
    for (;;) {
        core_str_t folder = {walk->path, walk->length};
        if (tree->list(tree->context, folder, &walk->cursor, &entry)) {
            if (!step_into(walk, entry.name)) return shwrite_other(work);
            walk->row = entry.row;
            if (entry.row != NULL) return true;
            walk->cursor.length = 0;
        } else {
            if (walk->length == walk->root) return false;
            climb(walk);
        }
    }
}
