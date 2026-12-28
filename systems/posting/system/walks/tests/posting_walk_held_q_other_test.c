#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_q_other(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 26u, 20u, '0', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_q", {"q_other", posting_walk_held_q_other})
