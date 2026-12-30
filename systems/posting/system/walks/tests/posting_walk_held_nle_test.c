#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_nle_later(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 26u, 20u, '5', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nle_renamed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 26u, 20u, '6', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nle_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 26u, 20u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nle_hidden(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 26u, 20u, '8', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nle_removed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 21u, 25u, '9', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_nle",
            {"nle_later", posting_walk_held_nle_later},
            {"nle_renamed", posting_walk_held_nle_renamed},
            {"nle_cancelled", posting_walk_held_nle_cancelled},
            {"nle_hidden", posting_walk_held_nle_hidden},
            {"nle_removed", posting_walk_held_nle_removed})
