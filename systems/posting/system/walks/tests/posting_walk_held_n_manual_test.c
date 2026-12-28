#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_n_manual_later(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nI", 22u, 24u, '5', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_manual_renamed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nI", 22u, 24u, '6', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_manual_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nI", 22u, 24u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_manual_hidden(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nI", 22u, 24u, '8', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_manual_removed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nI", 17u, 29u, '9', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_n_manual",
            {"n_manual_later", posting_walk_held_n_manual_later},
            {"n_manual_renamed", posting_walk_held_n_manual_renamed},
            {"n_manual_cancelled", posting_walk_held_n_manual_cancelled},
            {"n_manual_hidden", posting_walk_held_n_manual_hidden},
            {"n_manual_removed", posting_walk_held_n_manual_removed})
