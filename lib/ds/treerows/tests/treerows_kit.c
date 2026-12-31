#include <string.h>

#include "lib/ds/treerows/tests/treerows_kit.h"
#include "lib/sim/testfit/testfit.h"

enum { DEEPEST = 3, PATH_ROOM = 12, NO_PATH = KIT_PATHS };

static const char *const g_names[KIT_NAMES] = {"a", "a-", "a.c", "a0", "\xff"};
static char g_paths[KIT_PATHS][PATH_ROOM];

static uint32_t folder_of(uint32_t number) {
    return number < KIT_NAMES ? NO_PATH : number / KIT_NAMES - 1u;
}

core_str_t kit_path(uint32_t number) {
    char *text = g_paths[number];
    uint32_t chain[DEEPEST];
    uint32_t depth = 0;
    size_t length = 0;
    for (uint32_t step = number; step != NO_PATH; step = folder_of(step)) {
        chain[depth] = step;
        depth++;
    }
    while (depth != 0) {
        const char *name = g_names[chain[depth - 1u] % KIT_NAMES];
        memcpy(text + length, name, strlen(name));
        length += strlen(name);
        depth--;
        if (depth == 0) break;
        text[length] = '/';
        length++;
    }
    return (core_str_t){text, length};
}

treerows_row treerows_kit_row(treerows_mode mode, uint8_t text) {
    treerows_row row = {.size = mode == TREEROWS_REPOSITORY ? 0 : text};
    row.mode = mode & UINT8_MAX;
    memset(row.content, text, sizeof row.content);
    return row;
}

bool kit_same(const treerows_row *left, const treerows_row *right) {
    if (left == NULL || right == NULL) return left == right;
    return left->mode == right->mode && left->size == right->size &&
           memcmp(left->content, right->content, sizeof left->content) == 0;
}

bool treerows_kit_add(kit_base *into, core_str_t path, const treerows_row *row) {
    treerows_row *kept = &into->rows[into->base.count];
    if (into->base.count == KIT_PATHS || path.len > sizeof into->paths - into->base.path_bytes) return false;
    *kept = *row;
    kept->path_at = into->base.path_bytes;
    kept->path_length = testfit_u8(path.len);
    memcpy(into->paths + kept->path_at, path.ptr, path.len);
    into->base.path_bytes += kept->path_length;
    into->base.count++;
    into->base.rows = into->rows;
    into->base.paths = into->paths;
    return true;
}

static bool is_before(core_str_t left, core_str_t right) {
    for (size_t index = 0; index < left.len && index < right.len; index++) {
        unsigned char left_byte = (unsigned char)left.ptr[index];
        unsigned char right_byte = (unsigned char)right.ptr[index];
        if (left_byte != right_byte) return left_byte < right_byte;
    }
    return left.len < right.len;
}

static uint32_t path_after(const kit_tree *tree, core_str_t last) {
    uint32_t best = NO_PATH;
    for (uint32_t number = 0; number < KIT_PATHS; number++) {
        core_str_t path = kit_path(number);
        if (tree->rows[number].mode == TREEROWS_GONE || !is_before(last, path)) continue;
        if (best == NO_PATH || is_before(path, kit_path(best))) best = number;
    }
    return best;
}

bool kit_make(const kit_tree *tree, kit_base *into) {
    core_str_t last = {0};
    memset(into, 0, sizeof *into);
    for (uint32_t number = path_after(tree, last); number != NO_PATH; number = path_after(tree, last)) {
        last = kit_path(number);
        if (!treerows_kit_add(into, last, &tree->rows[number])) return false;
    }
    return true;
}

static bool is_below(uint32_t number, uint32_t folder) {
    for (uint32_t step = folder_of(number); step != NO_PATH; step = folder_of(step)) {
        if (step == folder) return true;
    }
    return false;
}

bool kit_clashes(const kit_tree *tree, uint32_t number) {
    for (uint32_t other = 0; other < KIT_PATHS; other++) {
        if (tree->rows[other].mode == TREEROWS_GONE) continue;
        if (is_below(other, number) || is_below(number, other)) return true;
    }
    return false;
}

static bool is_folder(const kit_tree *tree, uint32_t number) {
    for (uint32_t other = 0; other < KIT_PATHS; other++) {
        if (tree->rows[other].mode != TREEROWS_GONE && is_below(other, number)) return true;
    }
    return false;
}

static bool row_is(const kit_tree *tree, uint32_t number, const treerows_row *row) {
    if (tree->rows[number].mode == TREEROWS_GONE) return row == NULL;
    return row != NULL && kit_same(row, &tree->rows[number]);
}

static bool find_is(const treerows_view *view, const kit_tree *tree, uint32_t number) {
    treerows_entry entry;
    bool there = tree->rows[number].mode != TREEROWS_GONE || is_folder(tree, number);
    if (treerows_find(view, kit_path(number), &entry) != there) return false;
    return !there || (core_str_eq(entry.name, kit_path(number)) && row_is(tree, number, entry.row));
}

static uint32_t child_after(const kit_tree *tree, uint32_t folder, core_str_t last) {
    uint32_t best = NO_PATH;
    for (uint32_t name = 0; name < KIT_NAMES; name++) {
        uint32_t child = folder == NO_PATH ? name : (folder + 1u) * KIT_NAMES + name;
        if (child >= KIT_PATHS || !is_before(last, kit_path(name))) continue;
        if (tree->rows[child].mode == TREEROWS_GONE && !is_folder(tree, child)) continue;
        if (best == NO_PATH || is_before(kit_path(name), kit_path(best % KIT_NAMES))) best = child;
    }
    return best;
}

static bool list_is(const treerows_view *view, const kit_tree *tree, uint32_t folder) {
    core_str_t text = folder == NO_PATH ? (core_str_t){0} : kit_path(folder);
    treerows_cursor cursor = {0};
    treerows_entry entry;
    core_str_t last = {0};
    for (uint32_t child = child_after(tree, folder, last); child != NO_PATH; child = child_after(tree, folder, last)) {
        last = kit_path(child % KIT_NAMES);
        if (!treerows_list(view, text, &cursor, &entry)) return false;
        if (!core_str_eq(entry.name, last) || !row_is(tree, child, entry.row)) return false;
    }
    return !treerows_list(view, text, &cursor, &entry);
}

static bool next_is(const treerows_view *view, const kit_tree *tree) {
    treerows_cursor cursor = {0};
    treerows_entry entry;
    core_str_t last = {0};
    for (uint32_t number = path_after(tree, last); number != NO_PATH; number = path_after(tree, last)) {
        last = kit_path(number);
        if (!treerows_next(view, &cursor, &entry)) return false;
        if (!core_str_eq(entry.name, last) || !row_is(tree, number, entry.row)) return false;
    }
    return !treerows_next(view, &cursor, &entry);
}

bool kit_view_is(const treerows_view *view, const kit_tree *tree) {
    for (uint32_t number = 0; number < KIT_PATHS; number++) {
        if (!find_is(view, tree, number) || !list_is(view, tree, number)) return false;
    }
    return list_is(view, tree, NO_PATH) && next_is(view, tree);
}
