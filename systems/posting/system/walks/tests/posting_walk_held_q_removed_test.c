#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_q_removed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 20u, 26u, '9', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_q", {"q_removed", posting_walk_held_q_removed})
