#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_n_later(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 22u, 24u, '5', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_renamed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 22u, 24u, '6', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 22u, 24u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_hidden(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 22u, 24u, '8', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_removed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 17u, 29u, '9', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_other(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 27u, 19u, '0', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_n",
            {"n_later", posting_walk_held_n_later},
            {"n_renamed", posting_walk_held_n_renamed},
            {"n_cancelled", posting_walk_held_n_cancelled},
            {"n_hidden", posting_walk_held_n_hidden},
            {"n_removed", posting_walk_held_n_removed},
            {"n_other", posting_walk_held_n_other})
