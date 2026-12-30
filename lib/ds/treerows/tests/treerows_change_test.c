#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/treerows/tests/treerows_kit.h"

enum { NAME_BYTES = 4, LETTERS = 16, FIRST_SHIFT = 12, SHIFT = 4, MANY = TREEROWS_FILES + 1 };

static treerows_overlay g_overlay;
static kit_base g_base;
static treerows_row g_many[MANY];
static char g_names[MANY * NAME_BYTES + NAME_BYTES];

static const treerows_row g_plain = {.mode = TREEROWS_PLAIN};
static const treerows_row g_gone = {.mode = TREEROWS_GONE};

static core_str_t name_of(uint32_t number) {
    char *name = &g_names[(size_t)number * NAME_BYTES];
    for (uint32_t index = 0; index < NAME_BYTES; index++) {
        name[index] = "ABCDEFGHIJKLMNOP"[(number >> (FIRST_SHIFT - index * SHIFT)) % LETTERS];
    }
    return (core_str_t){name, NAME_BYTES};
}

static treerows_answer set(const char *path, const treerows_row *row) {
    return treerows_set(&g_overlay, core_str_from_cstr(path), row);
}

static bool sound(const char *first, const char *second, const char *third) {
    memset(&g_base, 0, sizeof g_base);
    return treerows_kit_add(&g_base, core_str_from_cstr(first), &g_plain) && treerows_kit_add(&g_base, core_str_from_cstr(second), &g_plain) &&
           treerows_kit_add(&g_base, core_str_from_cstr(third), &g_plain) && treerows_base_sound(&g_base.base);
}

static void t_paths_that_climb_are_refused(ctest_t *test) {
    static const char *const bad[] = {"", "/", "/etc", "..", "../x", "a/../b", "a/..", ".", "./a", "a/./b", "a/.", "a//b", "a/"};
    static const char *const good[] = {"a", "...", "..a", ".a/b..", "a/.../b", "a b", "\xff\x01/\\", "a/b/c/d"};
    memset(&g_overlay, 0, sizeof g_overlay);
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        CHECK_EQ_U64(test, set(bad[index], &g_plain), TREEROWS_BAD_PATH);
        CHECK(test, !sound(bad[index], "x", "y"));
    }
    CHECK_EQ_U64(test, treerows_set(&g_overlay, (core_str_t){"a\0b", 3}, &g_plain), TREEROWS_BAD_PATH);
    CHECK_EQ_U64(test, g_overlay.count, 0);
    for (size_t index = 0; index < sizeof good / sizeof good[0]; index++) {
        CHECK_EQ_U64(test, set(good[index], &g_plain), TREEROWS_SET);
    }
}

static void t_a_climbing_path_finds_nothing(ctest_t *test) {
    static const char *const bad[] = {"", "/", "/a/b", "a/", "a/../a/b", "./a", "a//b", "a/."};
    treerows_view view = {.overlay = &g_overlay};
    treerows_entry entry = {0};
    memset(&g_overlay, 0, sizeof g_overlay);
    CHECK_EQ_U64(test, set("a/b", &g_plain), TREEROWS_SET);
    for (size_t index = 0; index < sizeof bad / sizeof bad[0]; index++) {
        treerows_cursor cursor = {0};
        CHECK(test, !treerows_find(&view, core_str_from_cstr(bad[index]), &entry));
        if (index != 0) CHECK(test, !treerows_list(&view, core_str_from_cstr(bad[index]), &cursor, &entry));
    }
}

static void t_a_row_of_no_kind_is_refused(ctest_t *test) {
    treerows_row row = {.mode = TREEROWS_REPOSITORY + 1};
    memset(&g_overlay, 0, sizeof g_overlay);
    CHECK_EQ_U64(test, set("a", &row), TREEROWS_BAD_ROW);
    row = (treerows_row){.mode = TREEROWS_REPOSITORY, .size = 1};
    CHECK_EQ_U64(test, set("a", &row), TREEROWS_BAD_ROW);
    CHECK_EQ_U64(test, g_overlay.count, 0);
    row.size = 0;
    CHECK_EQ_U64(test, set("a", &row), TREEROWS_SET);
    CHECK_EQ_U64(test, set("a", &g_gone), TREEROWS_SET);
    CHECK_EQ_U64(test, g_overlay.count, 1);
}

static void t_a_full_overlay_still_changes_its_rows(ctest_t *test) {
    treerows_view view = {.overlay = &g_overlay};
    treerows_entry entry = {0};
    memset(&g_overlay, 0, sizeof g_overlay);
    for (uint32_t left = TREEROWS_CHANGES; left != 0; left--) {
        CHECK(test, treerows_set(&g_overlay, name_of(left - 1u), &g_plain) == TREEROWS_SET);
    }
    CHECK_EQ_U64(test, set("new", &g_plain), TREEROWS_FULL);
    CHECK_EQ_U64(test, set("AAAA", &g_gone), TREEROWS_SET);
    CHECK_EQ_U64(test, g_overlay.count, TREEROWS_CHANGES);
    CHECK(test, !treerows_find(&view, name_of(0), &entry));
    for (uint32_t number = 1; number < TREEROWS_CHANGES; number++) CHECK(test, treerows_find(&view, name_of(number), &entry));
}

static void t_a_base_is_sorted_and_each_path_stands_once(ctest_t *test) {
    CHECK(test, sound("a", "b", "c"));
    CHECK(test, !sound("a", "c", "b"));
    CHECK(test, !sound("a", "b", "b"));
    CHECK(test, sound("a-b", "a/x", "a0"));
    CHECK(test, !sound("a/x", "a-b", "a0"));
}

static void t_no_file_lies_below_a_file(ctest_t *test) {
    CHECK(test, !sound("a", "a/x", "b"));
    CHECK(test, !sound("a", "a-b", "a/x"));
    CHECK(test, !sound("a/b", "a/b-c", "a/b/x"));
    CHECK(test, sound("a/b-c", "a/b/x", "a/b/y"));
}

static void t_a_base_row_outside_of_its_memory_is_refused(ctest_t *test) {
    CHECK(test, sound("a", "b", "c"));
    g_base.rows[2].path_at = 3;
    CHECK(test, !treerows_base_sound(&g_base.base));
    g_base.rows[2].path_at = UINT32_MAX;
    CHECK(test, !treerows_base_sound(&g_base.base));
    CHECK(test, sound("a", "b", "c"));
    g_base.rows[1].mode = TREEROWS_GONE;
    CHECK(test, !treerows_base_sound(&g_base.base));
}

static void t_65536_files_are_the_most(ctest_t *test) {
    treerows_base base = {g_many, g_names, TREEROWS_FILES, sizeof g_names};
    treerows_view view;
    treerows_entry entry = {0};
    for (uint32_t number = 0; number < MANY; number++) {
        (void)name_of(number);
        g_many[number] = (treerows_row){.path_at = number * NAME_BYTES, .path_length = NAME_BYTES, .mode = TREEROWS_PLAIN};
    }
    g_names[TREEROWS_FILES * NAME_BYTES] = 'Z';
    CHECK(test, treerows_base_sound(&base));
    view = (treerows_view){base, NULL};
    CHECK(test, treerows_find(&view, core_str_from_cstr("PPPP"), &entry));
    base.count++;
    CHECK(test, !treerows_base_sound(&base));
}

static void t_a_file_and_a_folder_do_not_share_a_path(ctest_t *test) {
    treerows_view view = {.overlay = &g_overlay};
    memset(&g_overlay, 0, sizeof g_overlay);
    CHECK(test, sound("a/b/x", "a/c", "d"));
    view.base = g_base.base;
    CHECK_EQ_U64(test, set("d/new", &g_plain), TREEROWS_SET);
    CHECK(test, !treerows_view_sound(&view));
    CHECK_EQ_U64(test, set("d", &g_gone), TREEROWS_SET);
    CHECK(test, treerows_view_sound(&view));
    CHECK_EQ_U64(test, set("a/b", &g_plain), TREEROWS_SET);
    CHECK(test, !treerows_view_sound(&view));
    CHECK_EQ_U64(test, set("a/b/x", &g_gone), TREEROWS_SET);
    CHECK(test, treerows_view_sound(&view));
}

CTEST_SUITE("treerows_change",
            {"paths_that_climb_are_refused", t_paths_that_climb_are_refused},
            {"a_climbing_path_finds_nothing", t_a_climbing_path_finds_nothing},
            {"a_row_of_no_kind_is_refused", t_a_row_of_no_kind_is_refused},
            {"a_full_overlay_still_changes_its_rows", t_a_full_overlay_still_changes_its_rows},
            {"a_base_is_sorted_and_each_path_stands_once", t_a_base_is_sorted_and_each_path_stands_once},
            {"no_file_lies_below_a_file", t_no_file_lies_below_a_file},
            {"a_base_row_outside_of_its_memory_is_refused", t_a_base_row_outside_of_its_memory_is_refused},
            {"65536_files_are_the_most", t_65536_files_are_the_most},
            {"a_file_and_a_folder_do_not_share_a_path", t_a_file_and_a_folder_do_not_share_a_path})
