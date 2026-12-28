#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_nlea_hidden(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nlea", 24u, 22u, '8', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_nlea", {"nlea_hidden", posting_walk_held_nlea_hidden})
