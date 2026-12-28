#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_nle_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nle", 26u, 20u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_nle", {"nle_cancelled", posting_walk_held_nle_cancelled})
