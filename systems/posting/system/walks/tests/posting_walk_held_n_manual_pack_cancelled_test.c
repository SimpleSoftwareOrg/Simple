#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_n_manual_pack_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nIK", 0u, 46u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_n_manual_pack", {"n_manual_pack_cancelled", posting_walk_held_n_manual_pack_cancelled})
