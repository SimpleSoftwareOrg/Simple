#include <string.h>

#include "lib/ds/shgit/src/shgit_internal.h"

static void climb(shgit_walk *walk) {
    size_t whole = walk->length;
    while (walk->length > 0 && walk->path[walk->length - 1u] != '/') walk->length--;
    walk->cursor.length = whole - walk->length;
    memcpy(walk->cursor.last, walk->path + walk->length, walk->cursor.length);
    if (walk->length > 0) walk->length--;
}

static bool step_into(shgit_run *run, core_str_t name) {
    shgit_walk *walk = &run->walk;
    size_t slash = walk->length > 0 ? 1u : 0;
    if (name.len > TREEROWS_PATH_MOST - walk->length || slash > TREEROWS_PATH_MOST - walk->length - name.len) {
        run->not_ours = true;
        return false;
    }
    if (slash != 0) {
        walk->path[walk->length] = '/';
        walk->length++;
    }
    memcpy(walk->path + walk->length, name.ptr, name.len);
    walk->length += name.len;
    return true;
}

bool shgit_walk_next(shgit_run *run, const treerows_port *tree) {
    shgit_walk *walk = &run->walk;
    treerows_entry entry = {0};
    if (walk->row != NULL) climb(walk);
    for (;;) {
        core_str_t folder = {walk->path, walk->length};
        if (!tree->list(tree->context, folder, &walk->cursor, &entry)) {
            if (walk->length == 0) return false;
            climb(walk);
            continue;
        }
        if (!step_into(run, entry.name)) return false;
        walk->row = entry.row;
        if (entry.row != NULL) return true;
        walk->cursor.length = 0;
    }
}
