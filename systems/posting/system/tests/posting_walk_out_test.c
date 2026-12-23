#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_walk_rules.h"

static void out_lists_say(ctest_t *test, const char *story, const char *alerts, const char *waiting) {
    CHECK(test, walk_play(test, story));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says(alerts));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says(waiting));
}

static void t_a_post_that_is_out_asks_for_nothing(ctest_t *test) {
    static const char *const STORIES[] = {"nTdl", "ncdl", "nOdl", "nTdO"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
    out_lists_say(test, "nTdl", "alerts: 0 ", "waiting: 0\n");
    out_lists_say(test, "ncdl", "alerts: 0 ", "waiting: 0\n");
    out_lists_say(test, "nOdl", "alerts: 0 ", "waiting: 0\n");
}

static void t_a_new_text_keeps_its_row(ctest_t *test) {
    out_lists_say(test, "ncdle", "alert kind=draft_wait ", " rev=2 ch=1 state=draft ");
    CHECK(test, approval_kit_says(" action=approve "));
    out_lists_say(test, "nTdle", "alert kind=draft_wait ", " rev=2 ch=1 state=draft ");
}

static void t_a_lost_correction_keeps_its_row(ctest_t *test) {
    static const char *const STORIES[] = {"nleaxd", "nleacdx"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        out_lists_say(test, STORIES[index], "alert kind=pub_wait ", " rev=2 ch=1 state=waits_person action=resolve ");
        CHECK(test, walk_is_clean(test, STORIES[index]));
    }
}

static void t_a_post_that_never_left_keeps_its_row(ctest_t *test) {
    CHECK(test, walk_play(test, "nd"));
    walk_settle(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says(" rev=1 ch=1 state=stale ") && approval_kit_says(" action=approve "));
}

CTEST_SUITE("posting_walk_out",
            {"a_post_that_is_out_asks_for_nothing", t_a_post_that_is_out_asks_for_nothing},
            {"a_new_text_keeps_its_row", t_a_new_text_keeps_its_row},
            {"a_lost_correction_keeps_its_row", t_a_lost_correction_keeps_its_row},
            {"a_post_that_never_left_keeps_its_row", t_a_post_that_never_left_keeps_its_row})
