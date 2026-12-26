#include <string.h>

#include "lib/ds/shread/src/shread_internal.h"

void shread_walk_begin(shread_run *run) {
    run->walk.start = run->name;
    run->walk.spot = run->spot;
    run->walk.root = run->spot.length;
    run->walk.depth = 0;
}

static bool list_on(shread_run *run) {
    const treerows_port *tree = run->call.tree;
    shread_walk *walk = &run->walk;
    treerows_entry entry = {0};
    if (!tree->list(tree->context, shread_path(&walk->spot), &walk->cursor, &entry)) return false;
    if (!shread_add(&walk->spot, entry.name)) {
        run->not_ours = true;
        return false;
    }
    walk->spot.row = entry.row;
    return true;
}

static void climb_behind(shread_walk *walk) {
    size_t whole = walk->spot.length;
    (void)shread_climb(&walk->spot);
    size_t from = walk->spot.length == 0 ? 0 : walk->spot.length + 1u;
    walk->cursor.length = whole - from;
    memcpy(walk->cursor.last, walk->spot.path + from, whole - from);
}

bool shread_walk_next(shread_run *run, bool enter) {
    shread_walk *walk = &run->walk;
    walk->cursor.length = 0;
    if (enter && list_on(run)) {
        walk->depth++;
        return true;
    }
    while (walk->spot.length != walk->root && !run->not_ours) {
        climb_behind(walk);
        shread_spend(run, SHREAD_STEP);
        if (list_on(run)) return true;
        walk->depth--;
    }
    return false;
}

core_str_t shread_shown(shread_run *run) {
    const shread_walk *walk = &run->walk;
    core_str_t start = walk->start;
    size_t from = walk->root;
    size_t slash = 0;
    if (walk->spot.length != walk->root) {
        from += walk->root == 0 ? 0 : 1;
        slash = start.len != 0 && start.ptr[start.len - 1u] == '/' ? 0 : 1;
    }
    size_t rest = walk->spot.length - from;
    if (start.len > sizeof run->shown - TREEROWS_PATH_ROOM) {
        run->not_ours = true;
        return (core_str_t){run->shown, 0};
    }
    if (start.len != 0) memcpy(run->shown, start.ptr, start.len);
    if (slash != 0) run->shown[start.len] = '/';
    memcpy(run->shown + start.len + slash, walk->spot.path + from, rest);
    return (core_str_t){run->shown, start.len + slash + rest};
}
