#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_qp_later(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qp", 25u, 21u, '5', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_qp_renamed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qp", 25u, 21u, '6', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_qp_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qp", 25u, 21u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_qp_hidden(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qp", 25u, 21u, '8', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_qp_removed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qp", 20u, 26u, '9', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_qp",
            {"qp_later", posting_walk_held_qp_later},
            {"qp_renamed", posting_walk_held_qp_renamed},
            {"qp_cancelled", posting_walk_held_qp_cancelled},
            {"qp_hidden", posting_walk_held_qp_hidden},
            {"qp_removed", posting_walk_held_qp_removed})
