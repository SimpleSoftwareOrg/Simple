#include <string.h>

#include "lib/ds/shread/src/shread_internal.h"

enum { NESTED = 8, FOLLOWED = 32 };

typedef struct path_way {
    const shread_call *call;
    shread_spot *spot;
    size_t depth;
    size_t followed;
    core_str_t rest[NESTED];
} path_way;

core_str_t shread_path(const shread_spot *spot) {
    return (core_str_t){spot->path, spot->length};
}

bool shread_add(shread_spot *spot, core_str_t part) {
    size_t slash = spot->length == 0 ? 0 : 1;
    if (part.len > TREEROWS_PATH_MOST - slash || spot->length > TREEROWS_PATH_MOST - slash - part.len) return false;
    if (slash != 0) spot->path[spot->length] = '/';
    if (part.len != 0) memcpy(spot->path + spot->length + slash, part.ptr, part.len);
    spot->length += slash + part.len;
    return true;
}

void shread_leave(shread_spot *spot) {
    if (spot->length == 0) return;
    while (spot->length != 0 && spot->path[spot->length - 1u] != '/') spot->length--;
    if (spot->length != 0) spot->length--;
    spot->row = NULL;
}

bool shread_climb(shread_spot *spot) {
    bool below = spot->length != 0;
    shread_leave(spot);
    return below;
}

bool shread_is_folder(const treerows_row *row) {
    return row == NULL || row->mode == TREEROWS_REPOSITORY;
}

uint64_t shread_size(const treerows_row *row) {
    return shread_is_folder(row) ? SHREAD_FOLDER_SIZE : row->size;
}

static bool push(path_way *way, core_str_t text) {
    core_str_t place = way->call->place;
    if (text.len == 0 || way->depth == NESTED) return false;
    if (text.ptr[0] == '/') {
        if (place.len == 0 || !core_str_starts_with(text, place)) return false;
        text = shread_behind(text, place.len);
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
        *part = (core_str_t){rest->ptr + from, end - from};
        *rest = shread_behind(*rest, end);
        if (rest->len == 0) way->depth--;
        if (part->len != 0) return true;
    }
    return false;
}

static shread_found follow_link(path_way *way) {
    const treerows_port *tree = way->call->tree;
    core_str_t target = {0};
    way->followed++;
    if (way->followed > FOLLOWED || !tree->bytes(tree->context, way->spot->row, &target)) return SHREAD_OUTSIDE;
    shread_leave(way->spot);
    return push(way, target) ? SHREAD_FOUND : SHREAD_OUTSIDE;
}

static shread_found enter_file(path_way *way, bool follow) {
    uint8_t mode = way->spot->row->mode;
    bool last = way->depth == 0;
    if (mode == TREEROWS_LINK && (follow || !last)) return follow_link(way);
    if (last) return SHREAD_FOUND;
    return mode == TREEROWS_REPOSITORY ? SHREAD_OUTSIDE : SHREAD_NO_FOLDER;
}

static shread_found enter(path_way *way, core_str_t part, bool follow) {
    const treerows_port *tree = way->call->tree;
    treerows_entry entry = {0};
    if (shread_is(part, ".")) return SHREAD_FOUND;
    if (shread_is(part, "..")) return shread_climb(way->spot) ? SHREAD_FOUND : SHREAD_OUTSIDE;
    if (!shread_add(way->spot, part)) return SHREAD_OUTSIDE;
    if (!tree->find(tree->context, shread_path(way->spot), &entry)) return SHREAD_MISSING;
    way->spot->row = entry.row;
    return entry.row == NULL ? SHREAD_FOUND : enter_file(way, follow);
}

shread_found shread_resolve(const shread_run *run, core_str_t word, bool follow, shread_spot *spot) {
    path_way way = {.call = &run->call, .spot = spot};
    core_str_t part = {0};
    shread_found found = SHREAD_FOUND;
    spot->length = 0;
    spot->row = NULL;
    if (word.len == 0) return SHREAD_MISSING;
    if (!push(&way, word)) return SHREAD_OUTSIDE;
    while (found == SHREAD_FOUND && next_part(&way, &part)) found = enter(&way, part, follow);
    return found;
}

static shread_found open_input(shread_run *run) {
    if (run->input_read) return SHREAD_OUTSIDE;
    run->input_read = true;
    run->source = run->call.input;
    return SHREAD_FOUND;
}

static shread_found open_file(shread_run *run) {
    const treerows_port *tree = run->call.tree;
    shread_found found = shread_resolve(run, run->name, true, &run->spot);
    if (found != SHREAD_FOUND) return found;
    if (shread_is_folder(run->spot.row)) return SHREAD_IS_FOLDER;
    return tree->bytes(tree->context, run->spot.row, &run->source) ? SHREAD_FOUND : SHREAD_OUTSIDE;
}

shread_found shread_open(shread_run *run) {
    shread_found found = shread_is(run->name, "-") ? open_input(run) : open_file(run);
    run->open = found == SHREAD_FOUND;
    run->not_ours = found == SHREAD_OUTSIDE;
    return found;
}

void shread_advance(shread_run *run, size_t bytes) {
    run->source = shread_behind(run->source, bytes);
}
