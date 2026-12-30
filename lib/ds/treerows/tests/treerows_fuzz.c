#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/treerows/tests/treerows_kit.h"

enum { STEP = 3, MODES = 5, ONLY_FITTING = 0x80, TO_BASE = 0x40 };

static kit_tree g_old;
static kit_tree g_now;
static kit_base g_base;
static kit_base g_whole;
static treerows_overlay g_overlay;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static bool part_ok(const uint8_t *part, size_t length) {
    return length != 0 && !(length == 1 && part[0] == '.') && !(length == 2 && part[0] == '.' && part[1] == '.');
}

static bool path_ok(const uint8_t *data, size_t size) {
    size_t start = 0;
    for (size_t index = 0; index < size; index++) {
        if (data[index] == 0) return false;
        if (data[index] != '/') continue;
        if (!part_ok(data + start, index - start)) return false;
        start = index + 1u;
    }
    return size <= TREEROWS_PATH_MOST && part_ok(data + start, size - start);
}

static bool in_tree(core_str_t path) {
    for (uint32_t number = 0; number < KIT_PATHS; number++) {
        if (g_now.rows[number].mode != TREEROWS_GONE && core_str_eq(kit_path(number), path)) return true;
    }
    return false;
}

static bool any_clash(void) {
    for (uint32_t number = 0; number < KIT_PATHS; number++) {
        if (g_now.rows[number].mode != TREEROWS_GONE && kit_clashes(&g_now, number)) return true;
    }
    return false;
}

static bool change(const uint8_t *step, bool to_base) {
    uint32_t number = step[0] % KIT_PATHS;
    treerows_row row = treerows_kit_row((treerows_mode)(step[1] % MODES), step[2]);
    if (to_base != ((step[1] & TO_BASE) != 0)) return false;
    if ((to_base || (step[1] & ONLY_FITTING) != 0) && row.mode != TREEROWS_GONE && kit_clashes(&g_now, number)) return false;
    g_now.rows[number] = row;
    return true;
}

static void make_base(const uint8_t *data, size_t size) {
    for (size_t at = 0; at + STEP <= size; at += STEP) (void)change(data + at, true);
    g_old = g_now;
    require(kit_make(&g_old, &g_base));
    require(treerows_base_sound(&g_base.base));
}

static void make_overlay(const uint8_t *data, size_t size) {
    for (size_t at = 0; at + STEP <= size; at += STEP) {
        uint32_t number = data[at] % KIT_PATHS;
        if (!change(data + at, false)) continue;
        require(treerows_set(&g_overlay, kit_path(number), &g_now.rows[number]) == TREEROWS_SET);
    }
}

static void walk_to_the_end(const treerows_view *view) {
    treerows_cursor cursor = {0};
    treerows_entry entry;
    uint32_t steps = 0;
    while (steps <= KIT_NAMES && treerows_list(view, (core_str_t){0}, &cursor, &entry)) steps++;
    require(steps <= KIT_NAMES);
}

static void compare(const treerows_view *view) {
    uint8_t digest[TREEROWS_DIGEST_BYTES];
    uint8_t other[TREEROWS_DIGEST_BYTES];
    treerows_view whole = {.base = {0}};
    require(kit_view_is(view, &g_now));
    require(kit_make(&g_now, &g_whole));
    whole.base = g_whole.base;
    require(treerows_digest(view, digest) && treerows_digest(&whole, other));
    require(memcmp(digest, other, sizeof digest) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t text = {(const char *)data, size};
    treerows_view view = {.overlay = &g_overlay};
    treerows_entry entry;
    memset(&g_now, 0, sizeof g_now);
    memset(&g_overlay, 0, sizeof g_overlay);
    make_base(data, size);
    make_overlay(data, size);
    view.base = g_base.base;
    require(treerows_path_ok(text) == path_ok(data, size));
    require(treerows_find(&view, text, &entry) || !in_tree(text));
    require(treerows_view_sound(&view) == !any_clash());
    walk_to_the_end(&view);
    if (treerows_view_sound(&view)) compare(&view);
    return 0;
}
