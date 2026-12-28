#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_n_pause_later(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n^", 22u, 24u, '5', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_pause_renamed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n^", 22u, 24u, '6', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_pause_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n^", 22u, 24u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_pause_hidden(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n^", 22u, 24u, '8', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_pause_removed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n^", 17u, 29u, '9', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_n_pause",
            {"n_pause_later", posting_walk_held_n_pause_later},
            {"n_pause_renamed", posting_walk_held_n_pause_renamed},
            {"n_pause_cancelled", posting_walk_held_n_pause_cancelled},
            {"n_pause_hidden", posting_walk_held_n_pause_hidden},
            {"n_pause_removed", posting_walk_held_n_pause_removed})
