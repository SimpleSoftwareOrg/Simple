#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_ns_later(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"ns", 22u, 24u, '5', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_ns_renamed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"ns", 22u, 24u, '6', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_ns_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"ns", 22u, 24u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_ns_hidden(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"ns", 22u, 24u, '8', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_ns_removed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"ns", 17u, 29u, '9', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_ns",
            {"ns_later", posting_walk_held_ns_later},
            {"ns_renamed", posting_walk_held_ns_renamed},
            {"ns_cancelled", posting_walk_held_ns_cancelled},
            {"ns_hidden", posting_walk_held_ns_hidden},
            {"ns_removed", posting_walk_held_ns_removed})
