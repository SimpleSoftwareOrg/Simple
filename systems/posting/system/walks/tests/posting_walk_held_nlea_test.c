#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_nlea_later(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 24u, 22u, '5', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nlea_renamed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 24u, 22u, '6', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nlea_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 24u, 22u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nlea_hidden(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 24u, 22u, '8', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nlea_removed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 19u, 27u, '9', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nlea_other(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 31u, 15u, '0', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_nlea",
            {"nlea_later", posting_walk_held_nlea_later},
            {"nlea_renamed", posting_walk_held_nlea_renamed},
            {"nlea_cancelled", posting_walk_held_nlea_cancelled},
            {"nlea_hidden", posting_walk_held_nlea_hidden},
            {"nlea_removed", posting_walk_held_nlea_removed},
            {"nlea_other", posting_walk_held_nlea_other})
