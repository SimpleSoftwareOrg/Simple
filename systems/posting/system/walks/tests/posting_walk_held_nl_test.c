#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_held_kit.h"

static void posting_walk_held_nl_later(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 24u, 22u, '5', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nl_renamed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 24u, 22u, '6', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nl_cancelled(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 24u, 22u, '7', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nl_hidden(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 24u, 22u, '8', {0}};
    posting_walk_held_run_slice(test, &slice);
}

static void posting_walk_held_nl_removed(ctest_t *test) {
    const posting_walk_weekly_slice slice = {"nl", 19u, 27u, '9', {0}};
    posting_walk_held_run_slice(test, &slice);
}

CTEST_SUITE("posting_walk_held_nl",
            {"nl_later", posting_walk_held_nl_later},
            {"nl_renamed", posting_walk_held_nl_renamed},
            {"nl_cancelled", posting_walk_held_nl_cancelled},
            {"nl_hidden", posting_walk_held_nl_hidden},
            {"nl_removed", posting_walk_held_nl_removed})
