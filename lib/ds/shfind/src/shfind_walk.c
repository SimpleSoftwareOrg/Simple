#include <string.h>

#include "lib/ds/shfind/src/shfind_internal.h"

static core_str_t shown(const shfind_run *run) {
    return (core_str_t){run->shown, run->shown_length};
}

static bool show(shfind_run *run, core_str_t name) {
    size_t slash = run->shown_length == 0 || run->shown[run->shown_length - 1u] == '/' ? 0 : 1;
    if (name.len + slash > sizeof run->shown - run->shown_length) return false;
    if (slash != 0) run->shown[run->shown_length] = '/';
    if (name.len != 0) memcpy(run->shown + run->shown_length + slash, name.ptr, name.len);
    run->shown_length += slash + name.len;
    return true;
}

static bool has_ignore_file(const shfind_run *run, const shfind_spot *folder) {
    static const char *const names[] = {".ignore", ".rgignore"};
    const treerows_port *tree = run->call.tree;
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        shfind_spot spot = *folder;
        treerows_entry entry = {0};
        if (shfind_add(&spot, core_str_from_cstr(names[index])) && tree->find(tree->context, shfind_path(&spot), &entry)) return true;
    }
    return false;
}

static bool is_ignored_above(shfind_run *run) {
    shfind_spot *spot = &run->walk.target;
    *spot = run->walk.spot;
    bool more = run->ripgrep;
    while (more) {
        if (has_ignore_file(run, spot)) return true;
        more = shfind_climb(spot);
    }
    return false;
}

enum { DOUBLE_SLASH = sizeof "//" - 1 };

void shfind_walk_begin(shfind_run *run, core_str_t start) {
    shfind_walk *walk = &run->walk;
    bool doubled = start.len > 1 && start.ptr[start.len - 1u] == '/' && start.ptr[start.len - DOUBLE_SLASH] == '/';
    run->shown_length = 0;
    if (doubled || !show(run, start) || is_ignored_above(run)) run->not_ours = true;
    walk->active = true;
    walk->enter = true;
    walk->start = run->shown_length;
    walk->root = walk->spot.length;
    walk->depth = 0;
    walk->links = 0;
    run->stage = SHFIND_WALK;
}

static void climb_behind(shfind_run *run) {
    shfind_walk *walk = &run->walk;
    core_str_t name = shfind_base(shown(run));
    if (name.len > sizeof walk->cursor.last) name.len = 0;
    memcpy(walk->cursor.last, name.ptr, name.len);
    walk->cursor.length = name.len;
    run->shown_length -= name.len;
    if (run->shown_length > walk->start) run->shown_length--;
    if (walk->links != 0 && walk->spot.length == walk->root) {
        const shfind_link *link = &walk->link[walk->links - 1u];
        memcpy(walk->spot.path, link->path, link->length);
        walk->spot.length = link->length;
        walk->root = link->root;
        walk->links--;
        return;
    }
    (void)shfind_climb(&walk->spot);
}

static bool list_on(shfind_run *run) {
    const treerows_port *tree = run->call.tree;
    shfind_walk *walk = &run->walk;
    treerows_entry entry = {0};
    if (!tree->list(tree->context, shfind_path(&walk->spot), &walk->cursor, &entry)) return false;
    if (!shfind_add(&walk->spot, entry.name) || !show(run, entry.name)) run->not_ours = true;
    walk->spot.row = entry.row;
    return true;
}

static bool walk_next(shfind_run *run) {
    shfind_walk *walk = &run->walk;
    walk->cursor.length = 0;
    if (walk->enter && list_on(run)) {
        walk->depth++;
        return true;
    }
    while (walk->depth != 0) {
        climb_behind(run);
        shfind_spend(run, SHFIND_STEP);
        if (list_on(run)) return true;
        walk->depth--;
    }
    return false;
}

static bool is_below(core_str_t path, core_str_t folder) {
    if (folder.len == 0) return true;
    return core_str_starts_with(path, folder) && (path.len == folder.len || path.ptr[folder.len] == '/');
}

static bool goes_round(const shfind_walk *walk, core_str_t folder) {
    if (is_below(shfind_path(&walk->spot), folder)) return true;
    for (size_t index = 0; index < walk->links; index++) {
        if (is_below((core_str_t){walk->link[index].path, walk->link[index].length}, folder)) return true;
    }
    return false;
}

static bool enter_link(shfind_run *run) {
    shfind_walk *walk = &run->walk;
    core_str_t folder = shfind_path(&walk->target);
    (void)shfind_climb(&walk->spot);
    if (walk->links == SHFIND_LINKS || goes_round(walk, folder)) return false;
    shfind_link *link = &walk->link[walk->links];
    memcpy(link->path, walk->spot.path, walk->spot.length);
    link->length = walk->spot.length;
    link->root = walk->root;
    walk->links++;
    walk->spot = walk->target;
    walk->root = walk->spot.length;
    return true;
}

static void take_link(shfind_run *run) {
    shfind_walk *walk = &run->walk;
    shfind_found found = shfind_resolve(run, shfind_path(&walk->spot), &walk->target);
    bool folder = found == SHFIND_FOUND && shfind_is_folder(walk->target.row);
    if (!shfind_wanted_below(run, shown(run), folder)) return;
    if (found != SHFIND_FOUND) {
        run->name = shown(run);
        shfind_complain(run, found);
    } else if (!folder) {
        shfind_open_row(run, walk->target.row, false);
    } else {
        walk->enter = true;
        run->not_ours = run->not_ours || !enter_link(run);
    }
}

static void take_entry(shfind_run *run) {
    shfind_walk *walk = &run->walk;
    const treerows_row *row = walk->spot.row;
    bool folder = shfind_is_folder(row);
    walk->enter = false;
    if (!folder && row->mode == TREEROWS_LINK) {
        if (shfind_has(run, SHFIND_FOLLOW)) take_link(run);
        return;
    }
    if (!shfind_wanted_below(run, shown(run), folder)) return;
    if (folder) {
        walk->enter = true;
        run->not_ours = run->not_ours || (run->ripgrep && has_ignore_file(run, &walk->spot));
        return;
    }
    shfind_open_row(run, row, false);
}

void shfind_walk_step(shfind_run *run) {
    if (walk_next(run)) {
        take_entry(run);
        return;
    }
    run->walk.active = false;
    run->stage = SHFIND_OPERAND;
}
