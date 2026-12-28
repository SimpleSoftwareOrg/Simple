#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_qb_renamed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Qb", 0u, 46u, '6', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_qb", {"qb_renamed", posting_walk_held_qb_renamed})
