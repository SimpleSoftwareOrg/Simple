#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_qb_later(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qb", 0u, 46u, '5', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_qb_renamed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qb", 0u, 46u, '6', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_qb_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qb", 0u, 46u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_qb_hidden(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qb", 0u, 46u, '8', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_qb_removed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qb", 0u, 46u, '9', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_qb",
            {"qb_later", posting_walk_held_qb_later},
            {"qb_renamed", posting_walk_held_qb_renamed},
            {"qb_cancelled", posting_walk_held_qb_cancelled},
            {"qb_hidden", posting_walk_held_qb_hidden},
            {"qb_removed", posting_walk_held_qb_removed})
