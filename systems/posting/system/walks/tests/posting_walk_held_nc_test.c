#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_nc_later(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nc", 28u, 18u, '5', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nc_renamed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nc", 28u, 18u, '6', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nc_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nc", 28u, 18u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nc_hidden(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nc", 28u, 18u, '8', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nc_removed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nc", 23u, 23u, '9', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_nc",
            {"nc_later", posting_walk_held_nc_later},
            {"nc_renamed", posting_walk_held_nc_renamed},
            {"nc_cancelled", posting_walk_held_nc_cancelled},
            {"nc_hidden", posting_walk_held_nc_hidden},
            {"nc_removed", posting_walk_held_nc_removed})
