#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_q_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"Q", 25u, 21u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_q", {"q_cancelled", posting_walk_held_q_cancelled})
