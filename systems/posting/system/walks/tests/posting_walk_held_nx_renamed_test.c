#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_nx_renamed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nx", 23u, 23u, '6', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_nx", {"nx_renamed", posting_walk_held_nx_renamed})
