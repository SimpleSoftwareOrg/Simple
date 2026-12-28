#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_n_pause_removed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n^", 17u, 29u, '9', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_n_pause", {"n_pause_removed", posting_walk_held_n_pause_removed})
