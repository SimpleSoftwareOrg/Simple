#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_n_manual_pack_later(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nIK", 0u, 46u, '5', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_manual_pack_renamed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nIK", 0u, 46u, '6', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_manual_pack_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nIK", 0u, 46u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_manual_pack_hidden(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nIK", 0u, 46u, '8', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_n_manual_pack_removed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nIK", 0u, 46u, '9', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_n_manual_pack",
            {"n_manual_pack_later", posting_walk_held_n_manual_pack_later},
            {"n_manual_pack_renamed", posting_walk_held_n_manual_pack_renamed},
            {"n_manual_pack_cancelled", posting_walk_held_n_manual_pack_cancelled},
            {"n_manual_pack_hidden", posting_walk_held_n_manual_pack_hidden},
            {"n_manual_pack_removed", posting_walk_held_n_manual_pack_removed})
