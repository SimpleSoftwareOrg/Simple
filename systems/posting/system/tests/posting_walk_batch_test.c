#include <stdio.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_walk_rules.h"

enum { WALK_EMPTY_POST = APPROVAL_KIT_EVENT + 3 };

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

static void t_walk_a_held_post_leads_to_the_row_of_a_post_without_a_text(ctest_t *test) {
    static const char ROW[] = " state=held action=edit post_id=%s do=this post is approved already and waits for post %s: do first what its own row says,";
    char post_id[WALK_HEX];
    char words[sizeof ROW + 2 * WALK_HEX];
    char args[WALK_HEX + 32];
    uint8_t empty_id[EDITORIAL_ID_BYTES];
    posting_bench_id(empty_id, 0x10u, WALK_EMPTY_POST);
    walk_hex(empty_id, post_id);
    CHECK(test, walk_play(test, "Q"));
    walk_draft_without_event(test, walk_now()->channel, WALK_EMPTY_POST, "");
    CHECK(test, walk_act(test, 'X') && approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    (void)snprintf(words, sizeof words, ROW, post_id, post_id);
    CHECK(test, approval_kit_says(words));
    (void)snprintf(args, sizeof args, "{\"post_id\":\"%s\"}", post_id);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WITHDRAW, args));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}") && approval_kit_says("waiting: 0\n"));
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
            {"a_held_post_leads_to_the_row_of_a_post_without_a_text", t_walk_a_held_post_leads_to_the_row_of_a_post_without_a_text},
            {"the_week_sends_and_asks_nothing_wrong", t_walk_the_week_sends_and_asks_nothing_wrong})
