#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_q_later(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 25u, 21u, '5', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_q_renamed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 25u, 21u, '6', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_q_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 25u, 21u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_q_hidden(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 25u, 21u, '8', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_q_removed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 20u, 26u, '9', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_q_other(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 26u, 20u, '0', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_q",
            {"q_later", posting_walk_held_q_later},
            {"q_renamed", posting_walk_held_q_renamed},
            {"q_cancelled", posting_walk_held_q_cancelled},
            {"q_hidden", posting_walk_held_q_hidden},
            {"q_removed", posting_walk_held_q_removed},
            {"q_other", posting_walk_held_q_other})
