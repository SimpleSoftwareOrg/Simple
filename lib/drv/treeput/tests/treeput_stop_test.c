#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/treeput/tests/treeput_real.h"

enum { STOPS_LEAST = 30, STOPS_MOST = 400 };

typedef enum before_run { SLOT_NEW, SLOT_HOLDS_OLD, SLOT_HOLDS_OTHER } before_run;

static treeputreal real;
static treeputkit_tree old_tree;
static treeputkit_tree new_tree;
static treeputkit_tree other_tree;
static treeputkit_version old_version;
static treeputkit_version new_version;
static treeputkit_version other_version;

static bool make_versions(void) {
    bool good = treeputkit_put(&old_tree, "a", TREEROWS_PLAIN, 1) && treeputkit_put(&old_tree, "a-/a/a", TREEROWS_PLAIN, 2);
    good = good && treeputkit_put(&old_tree, "a-/a/b.c", TREEROWS_LINK, 3) && treeputkit_put(&old_tree, "b.c", TREEROWS_REPOSITORY, 4);
    good = good && treeputkit_put(&new_tree, "a/a/a", TREEROWS_EXECUTABLE, 1) && treeputkit_put(&new_tree, "a-/a/b.c", TREEROWS_LINK, 5);
    good = good && treeputkit_put(&new_tree, "b.c", TREEROWS_PLAIN, 6) && treeputkit_put(&new_tree, "\xc3\xa9/a", TREEROWS_REPOSITORY, 7);
    good = good && treeputkit_put(&other_tree, "a-/b.c/a", TREEROWS_PLAIN, 8);
    treeputkit_make(&old_tree, &old_version);
    treeputkit_make(&new_tree, &new_version);
    treeputkit_make(&other_tree, &other_version);
    return good;
}

static bool prepare(before_run state) {
    if (state == SLOT_NEW) return true;
    return treeputreal_to(&real, NULL, state == SLOT_HOLDS_OLD ? &old_version : &other_version) == TREEPUT_OK;
}

static bool run_until(uint32_t stop, before_run state) {
    if (!treeputreal_begin(&real) || !prepare(state)) return false;
    treeputstop_after(stop);
    if ((treeputreal_to(&real, &old_version, &new_version) == TREEPUT_OK) == treeputstop_stopped()) return false;
    treeputstop_after(TREEPUTREAL_NEVER);
    return true;
}

static bool repaired(uint32_t stop, before_run state, const treeputkit_version *held, const treeputkit_tree *wanted) {
    const treeputkit_version *version = wanted == &new_tree ? &new_version : &old_version;
    if (!run_until(stop, state)) return false;
    if (treeputreal_to(&real, held, version) != TREEPUT_OK || !treeputreal_is(&real, wanted)) return false;
    return treeputreal_end(&real);
}

static bool goes_back(uint32_t stop, before_run state) {
    if (!run_until(stop, state)) return false;
    if (treeputreal_to(&real, &old_version, &old_version) != TREEPUT_OK || !treeputreal_tree_is(&real, &old_tree)) return false;
    return treeputreal_end(&real);
}

static bool whole_run_ends(uint32_t stop, before_run state, bool *stopped) {
    if (!treeputreal_begin(&real) || !prepare(state)) return false;
    treeputstop_after(stop);
    *stopped = treeputreal_to(&real, &old_version, &new_version) != TREEPUT_OK;
    return treeputreal_end(&real);
}

static uint32_t count_repaired(before_run state) {
    uint32_t stop = 0;
    bool stopped = true;
    while (stopped && stop < STOPS_MOST) {
        if (!repaired(stop, state, &old_version, &new_tree)) return 0;
        if (!goes_back(stop, state)) return 0;
        if (!repaired(stop, state, &new_version, &new_tree)) return 0;
        if (!repaired(stop, state, &new_version, &old_tree)) return 0;
        if (!whole_run_ends(stop, state, &stopped)) return 0;
        stop++;
    }
    return stopped ? 0 : stop;
}

static void t_a_run_stopped_anywhere_is_repaired_by_the_next(ctest_t *test) {
    CHECK(test, make_versions());
    CHECK(test, count_repaired(SLOT_HOLDS_OLD) >= STOPS_LEAST);
}

static void t_a_stopped_first_run_is_repaired_by_the_next(ctest_t *test) {
    CHECK(test, make_versions());
    CHECK(test, count_repaired(SLOT_NEW) >= STOPS_LEAST);
}

static void t_a_stopped_run_over_another_tree_is_repaired_by_the_next(ctest_t *test) {
    CHECK(test, make_versions());
    CHECK(test, count_repaired(SLOT_HOLDS_OTHER) >= STOPS_LEAST);
}

static void t_a_note_of_another_machine_start_is_not_believed(ctest_t *test) {
    CHECK(test, make_versions());
    CHECK(test, treeputreal_begin(&real));
    CHECK_EQ_I64(test, treeputreal_to(&real, NULL, &old_version), TREEPUT_OK);
    CHECK_EQ_I64(test, treeputreal_to(&real, &old_version, &old_version), TREEPUT_OK);
    CHECK(test, !real.folder.report.anew);
    real.machine_start++;
    CHECK_EQ_I64(test, treeputreal_to(&real, &old_version, &old_version), TREEPUT_OK);
    CHECK(test, real.folder.report.anew);
    CHECK(test, treeputreal_is(&real, &old_tree));
    CHECK(test, treeputreal_end(&real));
}

CTEST_SUITE("treeput_stop",
            {"a_run_stopped_anywhere_is_repaired_by_the_next", t_a_run_stopped_anywhere_is_repaired_by_the_next},
            {"a_stopped_first_run_is_repaired_by_the_next", t_a_stopped_first_run_is_repaired_by_the_next},
            {"a_stopped_run_over_another_tree_is_repaired_by_the_next", t_a_stopped_run_over_another_tree_is_repaired_by_the_next},
            {"a_note_of_another_machine_start_is_not_believed", t_a_note_of_another_machine_start_is_not_believed})
