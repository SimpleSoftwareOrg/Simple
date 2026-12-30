#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/treeput/tests/treeput_calls.h"
#include "lib/drv/treeput/tests/treeput_real.h"

enum { STEPS = 200, SEED = 1278, FEW = 8, MANY = 80, MANY_EACH = 50, OLD_TIME = 1000000000, CHANGED_TEXT = 7 };

typedef struct marks {
    struct stat facts[TREEPUTKIT_PATHS];
} marks;

static treeputreal real;
static treeputkit_tree trees[2];
static treeputkit_version versions[2];
static marks before;
static marks after;

static uint32_t count_written(const treeputkit_tree *old, const treeputkit_tree *fresh) {
    uint32_t count = 0;
    for (uint32_t number = 0; number < TREEPUTKIT_PATHS; number++) {
        const treerows_row *row = &fresh->rows[number];
        const bool is_file = row->mode != TREEROWS_GONE && row->mode != TREEROWS_REPOSITORY;
        count += is_file && !treeputkit_same(row, &old->rows[number]) ? 1u : 0u;
    }
    return count;
}

static uint32_t count_removed(const treeputkit_tree *old, const treeputkit_tree *fresh) {
    uint32_t count = 0;
    for (uint32_t number = 0; number < TREEPUTKIT_PATHS; number++) {
        const uint8_t was = old->rows[number].mode;
        const uint8_t now = fresh->rows[number].mode;
        count += was != TREEROWS_GONE && was != TREEROWS_REPOSITORY && (now == TREEROWS_GONE || now == TREEROWS_REPOSITORY) ? 1u : 0u;
    }
    return count;
}

static void check_steps(ctest_t *test, uint32_t part) {
    simrng_t random;
    uint32_t good = 0;
    CHECK(test, treeputreal_begin(&real));
    simrng_seed(&random, SEED + part);
    CHECK_EQ_I64(test, treeputreal_to(&real, NULL, &versions[0]), TREEPUT_OK);
    for (uint32_t step = 0; step < STEPS; step++) {
        const uint32_t old = step % 2u;
        const uint32_t fresh = 1u - old;
        const uint32_t most = step % MANY_EACH == 0 ? MANY : FEW;
        trees[fresh] = trees[old];
        treeputkit_change(&trees[fresh], &random, 1u + (simrng_below(&random, most) & UINT32_MAX));
        treeputkit_make(&trees[fresh], &versions[fresh]);
        if (treeputreal_to(&real, &versions[old], &versions[fresh]) != TREEPUT_OK || real.folder.report.anew) break;
        if (real.folder.report.written != count_written(&trees[old], &trees[fresh])) break;
        if (real.folder.report.removed != count_removed(&trees[old], &trees[fresh])) break;
        if (!treeputreal_is(&real, &trees[fresh])) break;
        good++;
    }
    CHECK_EQ_U64(test, good, STEPS);
    CHECK(test, treeputreal_end(&real));
}

static void t_the_folder_equals_the_tree(ctest_t *test) { check_steps(test, 0); }

static void t_the_folder_equals_the_tree_second_part(ctest_t *test) { check_steps(test, 1); }

static void t_the_folder_equals_the_tree_third_part(ctest_t *test) { check_steps(test, 2); }

static void t_the_folder_equals_the_tree_fourth_part(ctest_t *test) { check_steps(test, 3); }

static void t_the_folder_equals_the_tree_fifth_part(ctest_t *test) { check_steps(test, 4); }

static bool open_tree(int *tree) {
    const treeput_place place = {real.slot, "tree"};
    *tree = treeput_sys_libc.open(NULL, &place);
    return *tree >= 0;
}

static bool make_old(const treeputkit_tree *tree) {
    const struct timespec times[2] = {{.tv_sec = OLD_TIME}, {.tv_sec = OLD_TIME}};
    bool good = true;
    int top;
    if (!open_tree(&top)) return false;
    for (uint32_t number = 0; number < TREEPUTKIT_PATHS; number++) {
        if (tree->rows[number].mode == TREEROWS_GONE) continue;
        good = utimensat(top, treeputkit_path(number).ptr, times, CALL_THE_LINK_ITSELF) == 0 && good;
    }
    treeput_sys_libc.close(NULL, top);
    return good;
}

static bool look(const treeputkit_tree *tree, marks *into) {
    bool good = true;
    int top;
    if (!open_tree(&top)) return false;
    memset(into, 0, sizeof *into);
    for (uint32_t number = 0; number < TREEPUTKIT_PATHS; number++) {
        if (tree->rows[number].mode == TREEROWS_GONE) continue;
        good = fstatat(top, treeputkit_path(number).ptr, &into->facts[number], CALL_THE_LINK_ITSELF) == 0 && good;
    }
    treeput_sys_libc.close(NULL, top);
    return good;
}

static uint32_t count_kept(void) {
    uint32_t kept = 0;
    for (uint32_t number = 0; number < TREEPUTKIT_PATHS; number++) {
        const struct stat *old = &before.facts[number];
        const struct stat *now = &after.facts[number];
        kept += now->st_ino != 0 && old->st_ino == now->st_ino && now->st_mtime == OLD_TIME && old->st_mode == now->st_mode ? 1u : 0u;
    }
    return kept;
}

static bool put_five_files(void) {
    bool good = treeputkit_put(&trees[0], "a/a", TREEROWS_PLAIN, 1) && treeputkit_put(&trees[0], "a/b.c", TREEROWS_EXECUTABLE, 2);
    good = good && treeputkit_put(&trees[0], "a/a-", TREEROWS_PLAIN, 3) && treeputkit_put(&trees[0], "a-/a", TREEROWS_LINK, 0);
    good = good && treeputkit_put(&trees[0], "b.c", TREEROWS_PLAIN, 0);
    trees[1] = trees[0];
    good = good && treeputkit_put(&trees[1], "a/a", TREEROWS_PLAIN, CHANGED_TEXT) && treeputkit_put(&trees[1], "a/a-", TREEROWS_EXECUTABLE, 3);
    treeputkit_make(&trees[0], &versions[0]);
    treeputkit_make(&trees[1], &versions[1]);
    return good;
}

static void t_unchanged_files_keep_their_time(ctest_t *test) {
    CHECK(test, treeputreal_begin(&real));
    CHECK(test, put_five_files());
    CHECK_EQ_I64(test, treeputreal_to(&real, NULL, &versions[0]), TREEPUT_OK);
    CHECK(test, make_old(&trees[0]));
    CHECK(test, look(&trees[0], &before));
    CHECK_EQ_I64(test, treeputreal_to(&real, &versions[0], &versions[1]), TREEPUT_OK);
    CHECK(test, look(&trees[1], &after));
    CHECK(test, treeputreal_is(&real, &trees[1]));
    CHECK_EQ_U64(test, count_kept(), 3);
    CHECK_EQ_U64(test, real.folder.report.written, 2);
    CHECK(test, treeputreal_end(&real));
}

static void t_the_same_tree_again_changes_nothing(ctest_t *test) {
    CHECK(test, treeputreal_begin(&real));
    CHECK(test, treeputkit_put(&trees[0], "a/a", TREEROWS_PLAIN, 1));
    treeputkit_make(&trees[0], &versions[0]);
    CHECK_EQ_I64(test, treeputreal_to(&real, &versions[0], &versions[0]), TREEPUT_OK);
    CHECK(test, real.folder.report.anew);
    treeputstop_after(1);
    CHECK_EQ_I64(test, treeputreal_to(&real, &versions[0], &versions[0]), TREEPUT_OK);
    CHECK(test, !treeputstop_stopped() && !real.folder.report.anew);
    CHECK_EQ_U64(test, real.folder.report.written, 0);
    CHECK(test, treeputreal_is(&real, &trees[0]));
    CHECK(test, treeputreal_end(&real));
}

static bool put_overlay(treerows_overlay *overlay) {
    const treerows_row gone = {.mode = TREEROWS_GONE};
    const treerows_row fresh = treeputkit_row(TREEROWS_PLAIN, CHANGED_TEXT);
    bool good = treeputkit_put(&trees[0], "a/a/a", TREEROWS_PLAIN, 1) && treeputkit_put(&trees[0], "b.c", TREEROWS_PLAIN, 2);
    good = good && treeputkit_put(&trees[1], "a-/a", TREEROWS_PLAIN, CHANGED_TEXT) && treeputkit_put(&trees[1], "b.c", TREEROWS_PLAIN, 2);
    treeputkit_make(&trees[0], &versions[0]);
    versions[1].view = (treerows_view){versions[0].view.base, overlay};
    return good && treerows_set(overlay, core_str_from_cstr("a/a/a"), &gone) == TREEROWS_SET
        && treerows_set(overlay, core_str_from_cstr("a-/a"), &fresh) == TREEROWS_SET;
}

static void t_changes_on_top_of_a_version_are_laid(ctest_t *test) {
    static treerows_overlay overlay;
    CHECK(test, put_overlay(&overlay));
    CHECK(test, treeputreal_begin(&real));
    CHECK_EQ_I64(test, treeputreal_to(&real, NULL, &versions[0]), TREEPUT_OK);
    CHECK_EQ_I64(test, treeputreal_to(&real, &versions[0], &versions[1]), TREEPUT_OK);
    CHECK(test, !real.folder.report.anew && treeputreal_is(&real, &trees[1]));
    CHECK_EQ_I64(test, treeputreal_to(&real, &versions[1], &versions[0]), TREEPUT_OK);
    CHECK(test, !real.folder.report.anew && treeputreal_is(&real, &trees[0]));
    CHECK(test, treeputreal_end(&real));
}

CTEST_SUITE("treeput_steps",
            {"the_folder_equals_the_tree", t_the_folder_equals_the_tree},
            {"the_folder_equals_the_tree_second_part", t_the_folder_equals_the_tree_second_part},
            {"the_folder_equals_the_tree_third_part", t_the_folder_equals_the_tree_third_part},
            {"the_folder_equals_the_tree_fourth_part", t_the_folder_equals_the_tree_fourth_part},
            {"the_folder_equals_the_tree_fifth_part", t_the_folder_equals_the_tree_fifth_part},
            {"unchanged_files_keep_their_time", t_unchanged_files_keep_their_time},
            {"the_same_tree_again_changes_nothing", t_the_same_tree_again_changes_nothing},
            {"changes_on_top_of_a_version_are_laid", t_changes_on_top_of_a_version_are_laid})
