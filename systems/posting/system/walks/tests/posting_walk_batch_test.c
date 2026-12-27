#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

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

static bool walk_plans_a_pack(ctest_t *test) {
    if (!walk_play(test, "Im")) return false;
    if (!walk_act(test, 'e') || !walk_act(test, 'a') || !walk_act(test, 'p')) return false;
    walk_settle(test);
    return walk_online() == 0;
}

static void t_walk_a_person_posts_the_pack(ctest_t *test) {
    static const char *const STORIES[] = {"Im", "IR", "xIm", "xIR", "hIm", "hIR", "ZIBS", "ZSIB", "QIS"};
    CHECK(test, walk_plans_a_pack(test) && walk_take_named(test, "manual_posted"));
    CHECK_EQ_U64(test, walk_online(), 1);
    CHECK_EQ_U64(test, walk_now()->finding_count, 0);
    walk_settle(test);
    CHECK(test, !walk_take_named(test, "manual_posted"));
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
}

static void t_walk_a_person_skips_the_pack(ctest_t *test) {
    CHECK(test, walk_plans_a_pack(test) && walk_take_named(test, "manual_skip"));
    walk_settle(test);
    CHECK(test, !walk_take_named(test, "manual_posted"));
    CHECK_EQ_U64(test, walk_online(), 0);
}

static void t_walk_a_pack_nobody_wants_is_a_finding(ctest_t *test) {
    CHECK(test, walk_plans_a_pack(test));
    walk_take_back();
    CHECK(test, walk_take_named(test, "manual_posted"));
    CHECK_EQ_U64(test, walk_now()->finding_count, 1);
    CHECK_EQ_U64(test, walk_now()->findings[0].rule, WALK_RULE_WITHDRAW);
}

static const char *walk_goes_out_after_the_switch(ctest_t *test, const char *lacks) {
    CHECK(test, walk_play(test, "ZIA"));
    walk_now()->finding_count = 0;
    walk_now()->is_named = strcmp(lacks, "name") != 0;
    walk_now()->is_ahead = strcmp(lacks, "time") != 0;
    walk_now()->has_pack = strcmp(lacks, "pack") == 0;
    (void)walk_week_goes_out(test);
    walk_run();
    CHECK_EQ_U64(test, walk_now()->call.is_open, 1);
    return walk_now()->finding_count == 0 ? "" : walk_now()->findings[0].words;
}

static void t_walk_a_plan_that_lies_ahead_may_go_out_after_the_switch(ctest_t *test) {
    CHECK_EQ_STR(test, walk_goes_out_after_the_switch(test, ""), "");
    CHECK(test, strstr(walk_goes_out_after_the_switch(test, "name"), "the switch did not name") != NULL);
    CHECK(test, strstr(walk_goes_out_after_the_switch(test, "time"), "something old") != NULL);
    CHECK(test, strstr(walk_goes_out_after_the_switch(test, "pack"), "a person had as a pack") != NULL);
}

static void t_walk_the_switch_names_what_goes_out(ctest_t *test) {
    walk_named post = {.utc = POSTING_BENCH_START_UTC + 5400, .count = 1, .title = "Winter Show"};
    CHECK(test, walk_answer_names("Updated.\nWinter Show at 11:30, to stop it call withdraw\n", &post));
    CHECK(test, !walk_answer_names("Updated.\nWinter Show at 11:00, to stop it call withdraw\n", &post));
    CHECK(test, !walk_answer_names("Updated.\nWinter Show at 11:30\n", &post));
    CHECK(test, !walk_answer_names("Updated.\nWinter Show\nat 11:30, to stop it call withdraw\n", &post));
    CHECK(test, !walk_answer_names("Updated channel.\n", &post));
    post.count = 2;
    CHECK(test, !walk_answer_names("Winter Show at 11:30, call withdraw\n", &post));
    CHECK(test, walk_answer_names("Winter Show at 11:30, call withdraw\nWinter Show at 11:45, call withdraw", &post));
}

static void t_walk_an_opened_pack_sends_nothing_after_the_switch(ctest_t *test) {
    CHECK(test, walk_play(test, "ZIBK"));
    CHECK_EQ_U64(test, walk_now()->has_pack, 1);
    CHECK(test, walk_act(test, 'A'));
    walk_run();
    CHECK_EQ_U64(test, walk_now()->call.is_open, 0);
    CHECK_EQ_U64(test, walk_now()->finding_count, 0);
}

static void t_walk_a_rejected_text_gives_the_yes_before_back(ctest_t *test) {
    CHECK(test, walk_play(test, "lealeCa"));
    CHECK_EQ_U64(test, walk_now()->approved_text, 2);
    walk_give_up_what_waits();
    CHECK_EQ_U64(test, walk_now()->approved_text, 1);
    CHECK(test, walk_old_words() == NULL);
    CHECK(test, walk_play(test, "lealeCa"));
    walk_now()->text_before = 9;
    walk_give_up_what_waits();
    CHECK(test, walk_old_words() != NULL);
    CHECK(test, walk_play(test, "leCa"));
    walk_give_up_what_waits();
    CHECK_EQ_U64(test, walk_now()->approved_text, 0);
    CHECK(test, walk_play(test, "leac"));
    walk_give_up_what_waits();
    CHECK_EQ_U64(test, walk_now()->approved_text, 1);
}

static void t_walk_every_setting_arrives(ctest_t *test) {
    static const char *const STORIES[] = {"lV", "lVV", "ld", "ldG", "ldU", "ldGU", "lC", "lD", "lDC", "lI", "lIA", "2o", "2oo", "lm", "lR", "lmR",
                                          "lH", "lHP", "lE", "lEP", "lk", "lz", "lkz", "nlV", "WNV", "hlR", "3lmR", "3lk", "4lI", "4lz"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_play(test, STORIES[index]));
}

static void walk_misses(ctest_t *test, uint8_t *setting, uint8_t value) {
    const uint8_t before = *setting;
    CHECK(test, walk_has_arrived('V'));
    *setting = value;
    CHECK(test, !walk_has_arrived('V'));
    CHECK(test, !walk_act(test, value == WALK_HIDDEN ? 'V' : 'R'));
    *setting = before;
}

static void t_walk_a_setting_that_does_not_arrive_is_not_played(ctest_t *test) {
    CHECK(test, walk_play(test, "2l"));
    walk_misses(test, &walk_now()->place, WALK_PLACE_OTHER);
    CHECK(test, walk_play(test, "2l"));
    walk_misses(test, &walk_now()->place, WALK_PLACE_NONE);
    CHECK(test, walk_play(test, "2l"));
    walk_misses(test, &walk_now()->is_by_hand, 1);
    CHECK(test, walk_play(test, "2l"));
    walk_misses(test, &walk_now()->twin.is_off, 1);
    CHECK(test, walk_play(test, "2l"));
    walk_misses(test, &walk_now()->status, WALK_HIDDEN);
    CHECK(test, walk_play(test, "ld"));
    CHECK(test, walk_has_arrived('d'));
    CHECK(test, !walk_has_arrived('G'));
}

CTEST_SUITE("posting_walk_batch",
            {"post_planned_for_later", t_walk_from_a_post_planned_for_later},
            {"full_week", t_walk_from_a_full_week},
            {"live_post_of_an_open_week", t_walk_from_a_live_post_of_an_open_week},
            {"week_that_went_out", t_walk_from_a_week_that_went_out},
            {"a_text_that_is_only_written_takes_no_withdrawal_back", t_walk_a_text_that_is_only_written_takes_no_withdrawal_back},
            {"a_held_post_leads_to_the_row_of_a_post_without_a_text", t_walk_a_held_post_leads_to_the_row_of_a_post_without_a_text},
            {"the_week_sends_and_asks_nothing_wrong", t_walk_the_week_sends_and_asks_nothing_wrong},
            {"a_person_posts_the_pack", t_walk_a_person_posts_the_pack},
            {"a_person_skips_the_pack", t_walk_a_person_skips_the_pack},
            {"a_pack_nobody_wants_is_a_finding", t_walk_a_pack_nobody_wants_is_a_finding},
            {"a_plan_that_lies_ahead_may_go_out_after_the_switch", t_walk_a_plan_that_lies_ahead_may_go_out_after_the_switch},
            {"the_switch_names_what_goes_out", t_walk_the_switch_names_what_goes_out},
            {"an_opened_pack_sends_nothing_after_the_switch", t_walk_an_opened_pack_sends_nothing_after_the_switch},
            {"a_rejected_text_gives_the_yes_before_back", t_walk_a_rejected_text_gives_the_yes_before_back},
            {"every_setting_arrives", t_walk_every_setting_arrives},
            {"a_setting_that_does_not_arrive_is_not_played", t_walk_a_setting_that_does_not_arrive_is_not_played})
