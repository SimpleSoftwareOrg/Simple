#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_nx_later(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nx", 23u, 23u, '5', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nx_renamed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nx", 23u, 23u, '6', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nx_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nx", 23u, 23u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nx_hidden(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nx", 23u, 23u, '8', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nx_removed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nx", 18u, 28u, '9', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_nx",
            {"nx_later", posting_walk_held_nx_later},
            {"nx_renamed", posting_walk_held_nx_renamed},
            {"nx_cancelled", posting_walk_held_nx_cancelled},
            {"nx_hidden", posting_walk_held_nx_hidden},
            {"nx_removed", posting_walk_held_nx_removed})
