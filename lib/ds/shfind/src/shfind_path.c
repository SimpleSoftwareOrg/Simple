#include <string.h>

#include "lib/ds/shfind/src/shfind_internal.h"

enum { NESTED = 8, FOLLOWED = 32 };

typedef struct path_way {
    const shfind_call *call;
    shfind_spot *spot;
    size_t depth;
    size_t followed;
    core_str_t rest[NESTED];
} path_way;

core_str_t shfind_path(const shfind_spot *spot) {
    return (core_str_t){spot->path, spot->length};
}

bool shfind_add(shfind_spot *spot, core_str_t part) {
    size_t slash = spot->length == 0 ? 0 : 1;
    if (part.len > TREEROWS_PATH_MOST - slash || spot->length > TREEROWS_PATH_MOST - slash - part.len) return false;
    if (slash != 0) spot->path[spot->length] = '/';
    if (part.len != 0) memcpy(spot->path + spot->length + slash, part.ptr, part.len);
    spot->length += slash + part.len;
    return true;
}

void shfind_leave(shfind_spot *spot) {
    if (spot->length == 0) return;
    while (spot->length != 0 && spot->path[spot->length - 1u] != '/') spot->length--;
    if (spot->length != 0) spot->length--;
    spot->row = NULL;
}

bool shfind_climb(shfind_spot *spot) {
    bool below = spot->length != 0;
    shfind_leave(spot);
    return below;
}

bool shfind_is_folder(const treerows_row *row) {
    return row == NULL || row->mode == TREEROWS_REPOSITORY;
}

static bool push(path_way *way, core_str_t text) {
    core_str_t place = way->call->place;
    if (text.len == 0 || way->depth == NESTED) return false;
    if (text.ptr[0] == '/') {
        if (place.len == 0 || !core_str_starts_with(text, place)) return false;
        text = shfind_behind(text, place.len);
        if (text.len != 0 && text.ptr[0] != '/') return false;
        way->spot->length = 0;
        way->spot->row = NULL;
    }
    way->rest[way->depth] = text;
    way->depth++;
    return true;
}

static bool next_part(path_way *way, core_str_t *part) {
    while (way->depth != 0) {
        core_str_t *rest = &way->rest[way->depth - 1u];
        size_t from = 0;
        while (from < rest->len && rest->ptr[from] == '/') from++;
        size_t end = from;
        while (end < rest->len && rest->ptr[end] != '/') end++;
        *part = shfind_part(*rest, from, end);
        *rest = shfind_behind(*rest, end);
        if (rest->len == 0) way->depth--;
        if (part->len != 0) return true;
    }
    return false;
}

static shfind_found follow_link(path_way *way) {
    const treerows_port *tree = way->call->tree;
    core_str_t target = {0};
    way->followed++;
    if (way->followed > FOLLOWED || !tree->bytes(tree->context, way->spot->row, &target)) return SHFIND_OUTSIDE;
    shfind_leave(way->spot);
    return push(way, target) ? SHFIND_FOUND : SHFIND_OUTSIDE;
}

static shfind_found enter(path_way *way, core_str_t part) {
    const treerows_port *tree = way->call->tree;
    treerows_entry entry = {0};
    if (shfind_is(part, ".")) return SHFIND_FOUND;
    if (shfind_is(part, "..")) return shfind_climb(way->spot) ? SHFIND_FOUND : SHFIND_OUTSIDE;
    if (!shfind_add(way->spot, part)) return SHFIND_OUTSIDE;
    if (!tree->find(tree->context, shfind_path(way->spot), &entry)) return SHFIND_MISSING;
    way->spot->row = entry.row;
    if (entry.row == NULL) return SHFIND_FOUND;
    if (entry.row->mode == TREEROWS_LINK) return follow_link(way);
    if (way->depth == 0) return SHFIND_FOUND;
    return entry.row->mode == TREEROWS_REPOSITORY ? SHFIND_OUTSIDE : SHFIND_NO_FOLDER;
}

static shfind_found go(path_way *way, core_str_t word) {
    core_str_t part = {0};
    shfind_found found = SHFIND_FOUND;
    if (!push(way, word)) return SHFIND_OUTSIDE;
    while (found == SHFIND_FOUND && next_part(way, &part)) found = enter(way, part);
    return found;
}

shfind_found shfind_resolve(const shfind_run *run, core_str_t word, shfind_spot *spot) {
    path_way way = {.call = &run->call, .spot = spot};
    spot->length = 0;
    spot->row = NULL;
    return word.len == 0 ? SHFIND_MISSING : go(&way, word);
}
