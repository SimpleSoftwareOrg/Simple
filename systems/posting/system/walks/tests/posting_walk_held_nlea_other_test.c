#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_nlea_other(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 31u, 15u, '0', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_nlea", {"nlea_other", posting_walk_held_nlea_other})
