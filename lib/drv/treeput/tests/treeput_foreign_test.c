#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/treeput/tests/treeput_calls.h"
#include "lib/drv/treeput/tests/treeput_real.h"

enum { DEEP = 1100, WIDE = 600, OWN_MODE = 0700, READ_MODE = 0500, NAME_BYTES = 96 };

static treeputreal real;
static treeputkit_tree trees[2];
static treeputkit_version versions[2];

static bool lay_first(void) {
    bool good = treeputkit_put(&trees[0], "a/a", TREEROWS_PLAIN, 1) && treeputkit_put(&trees[0], "a/a-", TREEROWS_PLAIN, 2);
    good = good && treeputkit_put(&trees[0], "a/b.c", TREEROWS_PLAIN, 3) && treeputkit_put(&trees[0], "b.c", TREEROWS_PLAIN, 4);
    trees[1] = trees[0];
    good = good && treeputkit_put(&trees[1], "a/a", TREEROWS_PLAIN, 5) && treeputkit_put(&trees[1], "a/a-", TREEROWS_GONE, 0);
    good = good && treeputkit_put(&trees[1], "a/\xc3\xa9", TREEROWS_PLAIN, 6);
    treeputkit_make(&trees[0], &versions[0]);
    treeputkit_make(&trees[1], &versions[1]);
    return good && treeputreal_begin(&real) && treeputreal_to(&real, NULL, &versions[0]) == TREEPUT_OK;
}

static bool step_is_right(bool anew) {
    return treeputreal_to(&real, &versions[0], &versions[1]) == TREEPUT_OK && real.folder.report.anew == anew && treeputreal_is(&real, &trees[1])
        && treeputreal_outside_is_untouched(&real);
}

static void t_a_link_that_leads_out_is_not_followed(ctest_t *test) {
    CHECK(test, lay_first());
    CHECK_EQ_I64(test, renameat(real.slot, "tree/a", real.slot, "tree/away"), 0);
    CHECK_EQ_I64(test, symlinkat("../../outside", real.slot, "tree/a"), 0);
    CHECK(test, step_is_right(true));
    CHECK(test, treeputreal_end(&real));
}

static void t_a_tree_that_is_a_link_is_not_followed(ctest_t *test) {
    CHECK(test, lay_first());
    CHECK_EQ_I64(test, renameat(real.slot, "tree", real.root, "away"), 0);
    CHECK_EQ_I64(test, symlinkat("../outside", real.slot, "tree"), 0);
    CHECK(test, step_is_right(true));
    CHECK_EQ_I64(test, renameat(real.root, "away", real.slot, "tree/away"), 0);
    CHECK(test, treeputreal_end(&real));
}

static void t_a_file_that_became_a_link_is_replaced(ctest_t *test) {
    CHECK(test, lay_first());
    CHECK_EQ_I64(test, unlinkat(real.slot, "tree/a/a", 0), 0);
    CHECK_EQ_I64(test, symlinkat("../../../outside/a", real.slot, "tree/a/a"), 0);
    CHECK_EQ_I64(test, symlinkat("../../../outside/a", real.slot, "tree/a/\xc3\xa9"), 0);
    CHECK_EQ_I64(test, symlinkat("../outside/a", real.slot, "new"), 0);
    CHECK(test, step_is_right(false));
    CHECK(test, treeputreal_end(&real));
}

static void t_a_link_of_the_tree_can_become_a_folder(ctest_t *test) {
    CHECK(test, treeputreal_begin(&real));
    CHECK(test, treeputkit_put(&trees[0], "a", TREEROWS_LINK, 2));
    CHECK(test, treeputkit_put(&trees[1], "a/a", TREEROWS_PLAIN, 5));
    treeputkit_make(&trees[0], &versions[0]);
    treeputkit_make(&trees[1], &versions[1]);
    CHECK_EQ_I64(test, treeputreal_to(&real, NULL, &versions[0]), TREEPUT_OK);
    CHECK(test, treeputreal_is(&real, &trees[0]));
    CHECK(test, step_is_right(false));
    CHECK(test, treeputreal_end(&real));
}

static bool make_file(int above, const char *name) {
    const int file = openat(above, name, CALL_OPEN_WRITE, OWN_MODE);
    return file >= 0 && close(file) == 0;
}

static bool make_deep(int above) {
    int folder = dup(above);
    for (uint32_t depth = 0; depth < DEEP && folder >= 0; depth++) {
        int inner;
        if (mkdirat(folder, "0", OWN_MODE) != 0 || !make_file(folder, "1")) return false;
        inner = openat(folder, "0", CALL_OPEN_FOLDER);
        (void)close(folder);
        folder = inner;
    }
    return folder >= 0 && symlinkat("/dev/null", folder, "2") == 0 && close(folder) == 0;
}

static bool make_wide(int above) {
    bool good = mkdirat(above, "wide", OWN_MODE) == 0;
    for (uint32_t number = 0; number < WIDE && good; number++) {
        char name[NAME_BYTES];
        (void)snprintf(name, sizeof name, "wide/file-%060u", number);
        good = make_file(above, name);
    }
    return good;
}

static bool make_closed(int above) {
    bool good = mkdirat(above, "closed", OWN_MODE) == 0 && mkdirat(above, "closed/inner", OWN_MODE) == 0 && make_file(above, "closed/inner/file");
    good = good && symlinkat("../../../outside", above, "closed/link") == 0;
    return good && fchmodat(above, "closed/inner", 0, 0) == 0 && fchmodat(above, "closed", READ_MODE, 0) == 0;
}

static void t_what_others_made_is_cleared_when_the_tree_is_laid_anew(ctest_t *test) {
    const treeput_place place = {.name = "tree"};
    treeput_place tree = place;
    int folder;
    CHECK(test, lay_first());
    tree.above = real.slot;
    folder = treeput_sys_libc.open(NULL, &tree);
    CHECK(test, folder >= 0 && make_deep(folder) && make_wide(folder) && make_closed(folder));
    CHECK_EQ_I64(test, fchmod(folder, READ_MODE), 0);
    treeput_sys_libc.close(NULL, folder);
    CHECK_EQ_I64(test, treeputreal_to(&real, NULL, &versions[1]), TREEPUT_OK);
    CHECK(test, treeputreal_is(&real, &trees[1]));
    CHECK(test, treeputreal_end(&real));
}

static void t_a_step_leaves_what_others_made(ctest_t *test) {
    struct stat facts;
    CHECK(test, treeputkit_put(&trees[0], "a-/a", TREEROWS_PLAIN, 1));
    CHECK(test, lay_first());
    CHECK(test, treeputkit_put(&trees[1], "a-/a", TREEROWS_GONE, 0));
    treeputkit_make(&trees[1], &versions[1]);
    CHECK_EQ_I64(test, mkdirat(real.slot, "tree/output", OWN_MODE), 0);
    CHECK(test, make_file(real.slot, "tree/output/file"));
    CHECK(test, make_file(real.slot, "tree/a-/file"));
    CHECK_EQ_I64(test, treeputreal_to(&real, &versions[0], &versions[1]), TREEPUT_OK);
    CHECK(test, !real.folder.report.anew);
    CHECK_EQ_I64(test, fstatat(real.slot, "tree/output/file", &facts, 0), 0);
    CHECK_EQ_I64(test, unlinkat(real.slot, "tree/a-/file", 0), 0);
    CHECK_EQ_I64(test, unlinkat(real.slot, "tree/a-", CALL_REMOVE_FOLDER), 0);
    CHECK_EQ_I64(test, unlinkat(real.slot, "tree/output/file", 0), 0);
    CHECK_EQ_I64(test, unlinkat(real.slot, "tree/output", CALL_REMOVE_FOLDER), 0);
    CHECK(test, treeputreal_is(&real, &trees[1]));
    CHECK(test, treeputreal_end(&real));
}

static void t_a_missing_file_makes_the_tree_new(ctest_t *test) {
    CHECK(test, lay_first());
    CHECK_EQ_I64(test, unlinkat(real.slot, "tree/a/a-", 0), 0);
    CHECK(test, step_is_right(true));
    CHECK(test, treeputreal_end(&real));
}

static void t_a_missing_folder_makes_the_tree_new(ctest_t *test) {
    CHECK(test, lay_first());
    CHECK_EQ_I64(test, renameat(real.slot, "tree/a", real.slot, "tree/away"), 0);
    CHECK(test, step_is_right(true));
    CHECK(test, treeputreal_end(&real));
}

static bool lay_without_folder(const char *path, uint8_t text) {
    bool good = lay_first();
    trees[1] = trees[0];
    good = good && treeputkit_put(&trees[1], path, TREEROWS_PLAIN, text);
    treeputkit_make(&trees[1], &versions[1]);
    good = good && renameat(real.slot, "tree/a", real.root, "away") == 0 && step_is_right(true);
    return renameat(real.root, "away", real.slot, "tree/away") == 0 && good;
}

static void t_a_missing_folder_with_a_changed_file_makes_the_tree_new(ctest_t *test) {
    CHECK(test, lay_without_folder("a/a", 5));
    CHECK(test, treeputreal_end(&real));
}

static void t_a_missing_folder_with_an_added_file_makes_the_tree_new(ctest_t *test) {
    CHECK(test, lay_without_folder("a/\xc3\xa9", 6));
    CHECK(test, treeputreal_end(&real));
}

static bool make_folder_with_file(const char *name, const char *file) {
    return mkdirat(real.slot, name, OWN_MODE) == 0 && make_file(real.slot, file);
}

static void t_a_folder_named_note_is_cleared(ctest_t *test) {
    CHECK(test, lay_first());
    CHECK_EQ_I64(test, unlinkat(real.slot, "note", 0), 0);
    CHECK(test, make_folder_with_file("note", "note/file"));
    CHECK(test, step_is_right(true));
    CHECK(test, treeputreal_end(&real));
}

static void t_a_folder_named_new_is_cleared(ctest_t *test) {
    CHECK(test, lay_first());
    CHECK(test, make_folder_with_file("new", "new/file"));
    CHECK(test, make_folder_with_file("old", "old/file"));
    CHECK(test, step_is_right(false));
    CHECK(test, treeputreal_end(&real));
}

static void t_a_folder_where_a_file_belongs_makes_the_tree_new(ctest_t *test) {
    CHECK(test, lay_first());
    CHECK_EQ_I64(test, mkdirat(real.slot, "tree/a/\xc3\xa9", OWN_MODE), 0);
    CHECK(test, make_file(real.slot, "tree/a/\xc3\xa9/file"));
    CHECK(test, step_is_right(true));
    CHECK(test, treeputreal_end(&real));
}

static void t_a_folder_with_another_note_is_laid_anew(ctest_t *test) {
    CHECK(test, lay_first());
    CHECK_EQ_I64(test, unlinkat(real.slot, "note", 0), 0);
    CHECK(test, step_is_right(true));
    CHECK(test, step_is_right(true));
    CHECK_EQ_I64(test, treeputreal_to(&real, &versions[1], &versions[0]), TREEPUT_OK);
    CHECK(test, !real.folder.report.anew);
    CHECK_EQ_I64(test, renameat(real.slot, "note", real.root, "note"), 0);
    CHECK_EQ_I64(test, symlinkat("../note", real.slot, "note"), 0);
    CHECK(test, step_is_right(true));
    CHECK_EQ_I64(test, unlinkat(real.root, "note", 0), 0);
    CHECK(test, treeputreal_end(&real));
}

CTEST_SUITE("treeput_foreign",
            {"a_link_that_leads_out_is_not_followed", t_a_link_that_leads_out_is_not_followed},
            {"a_tree_that_is_a_link_is_not_followed", t_a_tree_that_is_a_link_is_not_followed},
            {"a_file_that_became_a_link_is_replaced", t_a_file_that_became_a_link_is_replaced},
            {"a_link_of_the_tree_can_become_a_folder", t_a_link_of_the_tree_can_become_a_folder},
            {"what_others_made_is_cleared_when_the_tree_is_laid_anew", t_what_others_made_is_cleared_when_the_tree_is_laid_anew},
            {"a_step_leaves_what_others_made", t_a_step_leaves_what_others_made},
            {"a_missing_file_makes_the_tree_new", t_a_missing_file_makes_the_tree_new},
            {"a_missing_folder_makes_the_tree_new", t_a_missing_folder_makes_the_tree_new},
            {"a_missing_folder_with_a_changed_file_makes_the_tree_new", t_a_missing_folder_with_a_changed_file_makes_the_tree_new},
            {"a_missing_folder_with_an_added_file_makes_the_tree_new", t_a_missing_folder_with_an_added_file_makes_the_tree_new},
            {"a_folder_named_note_is_cleared", t_a_folder_named_note_is_cleared},
            {"a_folder_named_new_is_cleared", t_a_folder_named_new_is_cleared},
            {"a_folder_where_a_file_belongs_makes_the_tree_new", t_a_folder_where_a_file_belongs_makes_the_tree_new},
            {"a_folder_with_another_note_is_laid_anew", t_a_folder_with_another_note_is_laid_anew})
