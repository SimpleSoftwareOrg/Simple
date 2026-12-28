#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_n_manual_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nI", 22u, 24u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_n_manual", {"n_manual_cancelled", posting_walk_held_n_manual_cancelled})
