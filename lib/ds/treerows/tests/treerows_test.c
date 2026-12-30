#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/treerows/tests/treerows_kit.h"

enum { OLD = 1, NEW = 2 };

typedef struct words_tree {
    const treerows_view *view;
    core_str_t text;
} words_tree;

static kit_base g_base;
static treerows_overlay g_overlay;
static treerows_view g_view;
static char g_long[TREEROWS_PATH_MOST + 1];

static void begin(ctest_t *test, const char *const *paths, uint32_t count) {
    treerows_row row = treerows_kit_row(TREEROWS_PLAIN, OLD);
    memset(&g_base, 0, sizeof g_base);
    memset(&g_overlay, 0, sizeof g_overlay);
    for (uint32_t index = 0; index < count; index++) CHECK(test, treerows_kit_add(&g_base, core_str_from_cstr(paths[index]), &row));
    CHECK(test, treerows_base_sound(&g_base.base));
    g_view = (treerows_view){g_base.base, &g_overlay};
}

static void set(ctest_t *test, const char *path, treerows_mode mode) {
    treerows_row row = treerows_kit_row(mode, NEW);
    CHECK_EQ_U64(test, treerows_set(&g_overlay, core_str_from_cstr(path), &row), TREEROWS_SET);
}

static void lists(ctest_t *test, const char *folder, const char *const *names, uint32_t count) {
    treerows_cursor cursor = {0};
    treerows_entry entry = {0};
    for (uint32_t index = 0; index < count; index++) {
        CHECK(test, treerows_list(&g_view, core_str_from_cstr(folder), &cursor, &entry));
        CHECK(test, core_str_eq(entry.name, core_str_from_cstr(names[index])));
    }
    CHECK(test, !treerows_list(&g_view, core_str_from_cstr(folder), &cursor, &entry));
}

static void walks(ctest_t *test, const char *const *paths, uint32_t count) {
    treerows_cursor cursor = {0};
    treerows_entry entry = {0};
    for (uint32_t index = 0; index < count; index++) {
        CHECK(test, treerows_next(&g_view, &cursor, &entry));
        CHECK(test, core_str_eq(entry.name, core_str_from_cstr(paths[index])));
    }
    CHECK(test, !treerows_next(&g_view, &cursor, &entry));
}

static uint32_t text_at(const char *path) {
    treerows_entry entry = {0};
    return treerows_find(&g_view, core_str_from_cstr(path), &entry) && entry.row != NULL ? entry.row->content[0] : 0;
}

static bool has(const char *path) {
    treerows_entry entry = {0};
    return treerows_find(&g_view, core_str_from_cstr(path), &entry);
}

static void t_a_changed_file_hides_the_old_one(ctest_t *test) {
    static const char *const paths[] = {"lib/one.c", "lib/two.c"};
    static const char *const names[] = {"one.c", "two.c"};
    treerows_row changed = treerows_kit_row(TREEROWS_EXECUTABLE, NEW);
    treerows_cursor cursor = {0};
    treerows_entry entry = {0};
    begin(test, paths, 2);
    set(test, "lib/two.c", TREEROWS_EXECUTABLE);
    CHECK(test, treerows_find(&g_view, core_str_from_cstr("lib/two.c"), &entry));
    CHECK(test, kit_same(entry.row, &changed));
    CHECK_EQ_U64(test, text_at("lib/one.c"), OLD);
    lists(test, "lib", names, 2);
    walks(test, paths, 2);
    CHECK(test, treerows_next(&g_view, &cursor, &entry) && treerows_next(&g_view, &cursor, &entry));
    CHECK(test, kit_same(entry.row, &changed));
}

static void t_a_deleted_folder_is_not_listed(ctest_t *test) {
    static const char *const paths[] = {"lib/one.c", "lib/old/deep/two.c", "lib/old/three.c", "top"};
    static const char *const sorted[] = {"lib/old/deep/two.c", "lib/old/three.c", "lib/one.c", "top"};
    static const char *const before[] = {"old", "one.c"};
    static const char *const left[] = {"lib/one.c", "top"};
    begin(test, sorted, 4);
    lists(test, "lib", before, 2);
    set(test, paths[1], TREEROWS_GONE);
    lists(test, "lib", before, 2);
    set(test, paths[2], TREEROWS_GONE);
    lists(test, "lib", before + 1, 1);
    lists(test, "lib/old", NULL, 0);
    walks(test, left, 2);
    CHECK(test, !has("lib/old"));
    CHECK(test, !has("lib/old/three.c"));
    set(test, paths[2], TREEROWS_PLAIN);
    CHECK(test, has("lib/old/three.c"));
}

static void t_a_new_file_makes_its_folders(ctest_t *test) {
    static const char *const paths[] = {"lib/one.c"};
    static const char *const top[] = {"apps", "lib"};
    static const char *const desk[] = {"desk"};
    static const char *const file[] = {"main.c"};
    static const char *const all[] = {"apps/desk/main.c", "lib/one.c"};
    treerows_entry entry = {0};
    begin(test, paths, 1);
    set(test, "apps/desk/main.c", TREEROWS_PLAIN);
    lists(test, "", top, 2);
    lists(test, "apps", desk, 1);
    lists(test, "apps/desk", file, 1);
    lists(test, "apps/desk/main.c", NULL, 0);
    walks(test, all, 2);
    CHECK(test, treerows_find(&g_view, core_str_from_cstr("apps/desk"), &entry));
    CHECK(test, entry.row == NULL);
    CHECK(test, core_str_eq(entry.name, core_str_from_cstr("apps/desk")));
    CHECK(test, !has("app"));
}

static void t_a_folder_stands_before_the_names_that_go_on(ctest_t *test) {
    static const char *const paths[] = {"a-b/one", "a.c", "a/one", "a0"};
    static const char *const names[] = {"a", "a-b", "a.c", "a0"};
    begin(test, paths, 4);
    lists(test, "", names, 4);
    walks(test, paths, 4);
}

static void t_a_listing_goes_on_after_a_change(ctest_t *test) {
    static const char *const paths[] = {"a", "b", "d"};
    treerows_cursor cursor = {0};
    treerows_entry entry = {0};
    begin(test, paths, 3);
    CHECK(test, treerows_list(&g_view, (core_str_t){0}, &cursor, &entry));
    CHECK(test, treerows_list(&g_view, (core_str_t){0}, &cursor, &entry));
    set(test, "b", TREEROWS_GONE);
    set(test, "a0", TREEROWS_PLAIN);
    set(test, "c", TREEROWS_PLAIN);
    CHECK(test, treerows_list(&g_view, (core_str_t){0}, &cursor, &entry));
    CHECK(test, core_str_eq(entry.name, core_str_from_cstr("c")));
}

static void t_a_walk_goes_on_after_a_change(ctest_t *test) {
    static const char *const paths[] = {"a", "b", "d"};
    treerows_cursor cursor = {0};
    treerows_entry entry = {0};
    begin(test, paths, 3);
    CHECK(test, treerows_next(&g_view, &cursor, &entry));
    set(test, "a", TREEROWS_GONE);
    set(test, "A", TREEROWS_PLAIN);
    set(test, "a/new", TREEROWS_PLAIN);
    CHECK(test, treerows_next(&g_view, &cursor, &entry));
    CHECK(test, core_str_eq(entry.name, core_str_from_cstr("a/new")));
}

static void t_another_repository_is_one_row(ctest_t *test) {
    static const char *const paths[] = {"lib/one.c"};
    static const char *const names[] = {"lib", "other"};
    treerows_row other = treerows_kit_row(TREEROWS_REPOSITORY, NEW);
    treerows_entry entry = {0};
    begin(test, paths, 1);
    set(test, "other", TREEROWS_REPOSITORY);
    lists(test, "", names, 2);
    lists(test, "other", NULL, 0);
    CHECK(test, treerows_find(&g_view, core_str_from_cstr("other"), &entry));
    CHECK(test, kit_same(entry.row, &other));
    CHECK(test, treerows_view_sound(&g_view));
    set(test, "other/file", TREEROWS_PLAIN);
    CHECK(test, !treerows_view_sound(&g_view));
}

static void begin_longest(ctest_t *test) {
    treerows_row row = treerows_kit_row(TREEROWS_PLAIN, NEW);
    memset(g_long, 'x', sizeof g_long);
    g_long[TREEROWS_PATH_MOST - 2] = '/';
    begin(test, NULL, 0);
    CHECK_EQ_U64(test, treerows_set(&g_overlay, (core_str_t){g_long, sizeof g_long}, &row), TREEROWS_BAD_PATH);
    CHECK_EQ_U64(test, treerows_set(&g_overlay, (core_str_t){g_long, TREEROWS_PATH_MOST}, &row), TREEROWS_SET);
}

static void t_the_longest_path_is_found(ctest_t *test) {
    treerows_entry entry = {0};
    begin_longest(test);
    CHECK(test, treerows_find(&g_view, (core_str_t){g_long, TREEROWS_PATH_MOST}, &entry));
    CHECK(test, entry.row != NULL);
    CHECK(test, treerows_find(&g_view, (core_str_t){g_long, TREEROWS_PATH_MOST - 2}, &entry));
    CHECK(test, entry.row == NULL);
    CHECK(test, !treerows_find(&g_view, (core_str_t){g_long, sizeof g_long}, &entry));
}

static void t_the_longest_path_is_not_the_end(ctest_t *test) {
    core_str_t longest = {g_long, TREEROWS_PATH_MOST};
    treerows_cursor cursor = {0};
    treerows_entry entry = {0};
    begin_longest(test);
    set(test, "y", TREEROWS_PLAIN);
    CHECK(test, treerows_next(&g_view, &cursor, &entry));
    CHECK(test, core_str_eq(entry.name, longest));
    CHECK(test, treerows_next(&g_view, &cursor, &entry));
    CHECK(test, core_str_eq(entry.name, core_str_from_cstr("y")));
    CHECK(test, !treerows_next(&g_view, &cursor, &entry));
}

static void t_the_longest_path_is_listed(ctest_t *test) {
    core_str_t folder = {g_long, TREEROWS_PATH_MOST - 2};
    treerows_row row = treerows_kit_row(TREEROWS_PLAIN, NEW);
    treerows_cursor cursor = {0};
    treerows_entry entry = {0};
    begin_longest(test);
    CHECK(test, treerows_list(&g_view, folder, &cursor, &entry));
    CHECK(test, core_str_eq(entry.name, core_str_from_cstr("x")));
    g_long[TREEROWS_PATH_MOST - 1] = 'y';
    CHECK_EQ_U64(test, treerows_set(&g_overlay, (core_str_t){g_long, TREEROWS_PATH_MOST}, &row), TREEROWS_SET);
    CHECK(test, treerows_list(&g_view, folder, &cursor, &entry));
    CHECK(test, core_str_eq(entry.name, core_str_from_cstr("y")));
    CHECK(test, !treerows_list(&g_view, folder, &cursor, &entry));
    cursor.length = 0;
    CHECK(test, !treerows_list(&g_view, (core_str_t){g_long, TREEROWS_PATH_MOST}, &cursor, &entry));
}

static void t_a_version_without_changes_needs_no_overlay(ctest_t *test) {
    static const char *const paths[] = {"lib/one.c"};
    begin(test, paths, 1);
    g_view.overlay = NULL;
    CHECK(test, treerows_view_sound(&g_view));
    CHECK(test, has("lib/one.c"));
    walks(test, paths, 1);
}

static bool words_find(void *context, core_str_t path, treerows_entry *entry) {
    const words_tree *tree = context;
    return treerows_find(tree->view, path, entry);
}

static bool words_list(void *context, core_str_t folder, treerows_cursor *cursor, treerows_entry *entry) {
    const words_tree *tree = context;
    return treerows_list(tree->view, folder, cursor, entry);
}

static bool words_bytes(void *context, const treerows_row *row, core_str_t *bytes) {
    const words_tree *tree = context;
    if (row->mode == TREEROWS_REPOSITORY) return false;
    *bytes = tree->text;
    return true;
}

static void t_a_word_reads_through_the_port(ctest_t *test) {
    static const char *const paths[] = {"lib/one.c"};
    words_tree tree = {&g_view, core_str_from_cstr("text")};
    treerows_port port = {&tree, words_find, words_list, words_bytes};
    treerows_cursor cursor = {0};
    treerows_entry entry = {0};
    core_str_t bytes = {0};
    begin(test, paths, 1);
    CHECK(test, port.list(port.context, core_str_from_cstr("lib"), &cursor, &entry));
    CHECK(test, core_str_eq(entry.name, core_str_from_cstr("one.c")));
    CHECK(test, port.find(port.context, core_str_from_cstr("lib/one.c"), &entry));
    CHECK(test, entry.row != NULL && port.bytes(port.context, entry.row, &bytes));
    CHECK(test, core_str_eq(bytes, tree.text));
}

CTEST_SUITE("treerows",
            {"a_changed_file_hides_the_old_one", t_a_changed_file_hides_the_old_one},
            {"a_deleted_folder_is_not_listed", t_a_deleted_folder_is_not_listed},
            {"a_new_file_makes_its_folders", t_a_new_file_makes_its_folders},
            {"a_folder_stands_before_the_names_that_go_on", t_a_folder_stands_before_the_names_that_go_on},
            {"a_listing_goes_on_after_a_change", t_a_listing_goes_on_after_a_change},
            {"a_walk_goes_on_after_a_change", t_a_walk_goes_on_after_a_change},
            {"another_repository_is_one_row", t_another_repository_is_one_row},
            {"the_longest_path_is_found", t_the_longest_path_is_found},
            {"the_longest_path_is_not_the_end", t_the_longest_path_is_not_the_end},
            {"the_longest_path_is_listed", t_the_longest_path_is_listed},
            {"a_version_without_changes_needs_no_overlay", t_a_version_without_changes_needs_no_overlay},
            {"a_word_reads_through_the_port", t_a_word_reads_through_the_port})
