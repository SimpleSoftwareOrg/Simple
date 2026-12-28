#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_n_other(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"n", 27u, 19u, '0', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_n", {"n_other", posting_walk_held_n_other})
