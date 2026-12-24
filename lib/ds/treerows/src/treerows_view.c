#include <string.h>

#include "lib/ds/treerows/src/treerows_internal.h"

typedef struct view_key {
    size_t length;
    char bytes[TREEROWS_PATH_MOST + 1];
} view_key;

typedef struct view_walk {
    const treerows_view *view;
    core_str_t last;
    size_t below;
    view_key key;
} view_walk;

static const core_str_t lowest = {"\0", 1};
static const core_str_t slash = {"/", 1};
static const core_str_t behind_slash = {"0", 1};

_Static_assert('0' == '/' + 1, "the byte behind the slash");

static core_str_t key_text(const view_key *key) {
    return (core_str_t){key->bytes, key->length};
}

static bool key_add(view_key *key, core_str_t text) {
    if (text.len > sizeof key->bytes - key->length) return false;
    if (text.len != 0) memcpy(key->bytes + key->length, text.ptr, text.len);
    key->length += text.len;
    return true;
}

static bool first_from(const treerows_view *view, const view_key *key, treerows_entry *entry) {
    treerows_base changes = treerows_changes(view->overlay);
    treerows_place place = {treerows_seek(&view->base, key_text(key)), treerows_seek(&changes, key_text(key))};
    return treerows_take(view, &place, entry);
}

static bool any_below(const treerows_view *view, view_key *key, treerows_entry *entry) {
    return key_add(key, slash) && first_from(view, key, entry) && core_str_starts_with(entry->name, key_text(key));
}

bool treerows_has_below(const treerows_view *view, core_str_t folder) {
    view_key key = {0};
    treerows_entry entry;
    return key_add(&key, folder) && any_below(view, &key, &entry);
}

bool treerows_find(const treerows_view *view, core_str_t path, treerows_entry *entry) {
    view_key key = {0};
    if (!key_add(&key, path)) return false;
    if (first_from(view, &key, entry) && core_str_eq(entry->name, path)) return true;
    if (!any_below(view, &key, entry)) return false;
    *entry = (treerows_entry){{entry->name.ptr, path.len}, NULL};
    return true;
}

static void cursor_keep(treerows_cursor *cursor, core_str_t name) {
    memcpy(cursor->last, name.ptr, name.len);
    cursor->length = name.len;
}

bool treerows_next(const treerows_view *view, treerows_cursor *cursor, treerows_entry *entry) {
    view_key key = {0};
    if (!key_add(&key, (core_str_t){cursor->last, cursor->length}) || !key_add(&key, lowest)) return false;
    if (!first_from(view, &key, entry)) return false;
    cursor_keep(cursor, entry->name);
    return true;
}

static treerows_entry child_of(treerows_entry entry, size_t below) {
    core_str_t name = {entry.name.ptr + below, entry.name.len - below};
    const char *end = memchr(name.ptr, '/', name.len);
    if (end == NULL) return (treerows_entry){name, entry.row};
    return (treerows_entry){{name.ptr, (size_t)(end - name.ptr)}, NULL};
}

static bool first_behind_last(view_walk *walk, treerows_entry *entry) {
    while (first_from(walk->view, &walk->key, entry)) {
        if (!core_str_starts_with(entry->name, (core_str_t){walk->key.bytes, walk->below})) return false;
        *entry = child_of(*entry, walk->below);
        if (treerows_compare(entry->name, walk->last) == TREEROWS_BEHIND) return true;
        walk->key.length = walk->below;
        if (!key_add(&walk->key, entry->name) || !key_add(&walk->key, behind_slash)) return false;
    }
    return false;
}

static void prefer_shorter_folder(view_walk *walk, treerows_entry *entry) {
    for (size_t length = 1; length < entry->name.len; length++) {
        core_str_t folder = {entry->name.ptr, length};
        treerows_entry inside;
        if ((unsigned char)entry->name.ptr[length] > '/' || treerows_compare(folder, walk->last) != TREEROWS_BEHIND) continue;
        walk->key.length = walk->below;
        if (!key_add(&walk->key, folder) || !any_below(walk->view, &walk->key, &inside)) continue;
        *entry = (treerows_entry){folder, NULL};
        return;
    }
}

bool treerows_list(const treerows_view *view, core_str_t folder, treerows_cursor *cursor, treerows_entry *entry) {
    view_walk walk = {.view = view, .last = {cursor->last, cursor->length}};
    if (!key_add(&walk.key, folder)) return false;
    if (folder.len != 0 && !key_add(&walk.key, slash)) return false;
    walk.below = walk.key.length;
    if (!key_add(&walk.key, walk.last) || !key_add(&walk.key, lowest)) return false;
    if (!first_behind_last(&walk, entry)) return false;
    prefer_shorter_folder(&walk, entry);
    cursor_keep(cursor, entry->name);
    return true;
}
