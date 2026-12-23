#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_walk_rules.h"

static const char WALK_BATCH_ACTS[] = "clfxyvbaerwpmRHPkzCDTOSYNXBE";

static void t_walk_from_a_post_planned_for_later(ctest_t *test) {
    walk_acts_from(test, "Z", WALK_BATCH_ACTS);
}

static void t_walk_from_a_full_week(ctest_t *test) {
    walk_acts_from(test, "WN", WALK_BATCH_ACTS);
}

static void t_walk_from_a_live_post_of_an_open_week(ctest_t *test) {
    walk_acts_from(test, "Wpl", WALK_BATCH_ACTS);
}

static void t_walk_from_a_week_that_went_out(ctest_t *test) {
    walk_acts_from(test, "WNBl", WALK_BATCH_ACTS);
}

static void t_walk_a_text_that_is_only_written_takes_no_withdrawal_back(ctest_t *test) {
    CHECK(test, walk_play(test, "nl"));
    walk_take_back();
    CHECK(test, walk_act(test, 'e'));
    CHECK(test, walk_is_to_go());
    CHECK(test, walk_act(test, 'v'));
    CHECK(test, walk_is_to_go());
    CHECK(test, walk_act(test, 'b'));
    CHECK(test, !walk_is_to_go());
}

static void walk_held_post_names_the_missing_one(ctest_t *test, const char *start) {
    char words[80];
    CHECK(test, walk_play(test, start) && approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    (void)snprintf(words, sizeof words, " state=held action=approve post_id=%s ", walk_now()->neighbour);
    CHECK(test, approval_kit_says(words));
    CHECK(test, walk_act(test, 'N') && approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("waiting: 0\n"));
}

static void t_walk_the_week_sends_and_asks_nothing_wrong(ctest_t *test) {
    static const char *const STORIES[] = {"Q", "W", "QC", "QD", "Qwea", "WRea", "Wmea", "WHPea"};
    walk_held_post_names_the_missing_one(test, "Q");
    walk_held_post_names_the_missing_one(test, "W");
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
}

CTEST_SUITE("posting_walk_batch",
            {"post_planned_for_later", t_walk_from_a_post_planned_for_later},
            {"full_week", t_walk_from_a_full_week},
            {"live_post_of_an_open_week", t_walk_from_a_live_post_of_an_open_week},
            {"week_that_went_out", t_walk_from_a_week_that_went_out},
            {"a_text_that_is_only_written_takes_no_withdrawal_back", t_walk_a_text_that_is_only_written_takes_no_withdrawal_back},
            {"the_week_sends_and_asks_nothing_wrong", t_walk_the_week_sends_and_asks_nothing_wrong})
