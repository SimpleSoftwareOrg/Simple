#include <stdio.h>
#include <string.h>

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

static void walk_holds_it(ctest_t *test, int64_t missed_utc, uint64_t settings) {
    CHECK(test, walk_play(test, "Z"));
    walk_now()->settings = settings;
    walk_now()->missed_utc = missed_utc;
    (void)walk_week_goes_out(test);
    walk_run();
    CHECK_EQ_U64(test, walk_now()->call.is_open, 1);
}

static void t_walk_a_held_post_that_goes_out_is_a_finding(ctest_t *test) {
    walk_holds_it(test, 0, 0);
    CHECK_EQ_U64(test, walk_now()->finding_count, 0);
    walk_holds_it(test, 0, 1);
    CHECK_EQ_U64(test, walk_now()->finding_count, 1);
    CHECK_EQ_U64(test, walk_now()->findings[0].rule, WALK_RULE_HELD);
    walk_holds_it(test, walk_now()->planned_utc, 0);
    CHECK_EQ_U64(test, walk_now()->finding_count, 1);
    CHECK_EQ_U64(test, walk_now()->findings[0].rule, WALK_RULE_HELD);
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

static void t_walk_every_setting_of_a_channel_arrives(ctest_t *test) {
    static const char *const STORIES[] = {"Z!o", "Z!o!o", "Z!f", "Z!f!f", "Z!r", "Z!r!r", "Z!w", "Z!w!w", "n!Pweap!p", "n!Pweap!p!p", "Z!q", "Z!q!q",
                                          "Z!d", "Z!d!d", "Z!c", "Z!c!c", "Z!z", "Z!z!z", "Z!t!t", "Z!x!x", "Z!s!s", "Z!i!i",
                                          "Z!b!b", "Z!n!n", "Z!a", "l!o", "l!t", "Z!o!h", "n!h"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        const bool is_played = walk_play(test, STORIES[index]);
        if (!is_played) (void)fprintf(stderr, "not played: %s\n", STORIES[index]);
        CHECK(test, is_played);
    }
    CHECK(test, !walk_play(test, "Z!"));
    CHECK(test, !walk_play(test, "n!z"));
}

static void t_walk_every_other_setting_arrives(ctest_t *test) {
    static const char *const STORIES[] = {"Z!Z", "Z!B", "Z!e", "Z!D", "Z!D!D", "Z!H", "Z!H!H", "Z!X", "Z!X!X", "Z!g", "Z!g!g",
                                          "Z!I!I", "Z!1!1", "Z!2!2", "Z!L!L", "Z!m!m", "Z!j!j",
                                          "Z!E!E", "Z!K!K", "Z!W!W", "Z!u!u", "Z!v!v", "Z!F!F", "Z!J!J", "Z!S!S", "Z!A!A", "Z!O", "Z!N!N",
                                          "2!Tt", "Z!k", "Z!l", "n!A", "l!k", "l!l"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        const bool is_played = walk_play(test, STORIES[index]);
        if (!is_played) (void)fprintf(stderr, "not played: %s\n", STORIES[index]);
        CHECK(test, is_played);
    }
}

static void t_walk_the_two_sides_of_a_switch_may_differ(ctest_t *test) {
    static const struct {
        const char *story;
        uint8_t is_by_hand;
        char behind;
    } STORIES[] = {{"ZI", 1, 0}, {"ZI!H", 0, 'X'}, {"ZI!X", 0, 'H'}, {"ZI!H!X", 0, 0}, {"ZI!X!H", 0, 0}, {"ZI!HS", 0, 'X'}, {"ZI!HS!X", 0, 0},
                   {"ZI!XS!H", 0, 0}, {"Z!H", 1, 'X'}, {"Z!X", 1, 'H'}, {"Z!H!X", 1, 0}, {"Z!X!H", 1, 0}, {"ZI!HA", 0, 'X'}};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        const bool is_played = walk_play(test, STORIES[index].story);
        if (index + 1u < sizeof STORIES / sizeof STORIES[0]) CHECK(test, is_played);
        else CHECK(test, !is_played);
        CHECK_EQ_U64(test, walk_now()->is_by_hand, STORIES[index].is_by_hand);
        CHECK_EQ_U64(test, (uint32_t)walk_now()->behind, (uint32_t)STORIES[index].behind);
    }
}

static void t_walk_a_pack_that_was_posted_is_online_once(ctest_t *test) {
    CHECK(test, !walk_play(test, "Z!y"));
    CHECK(test, !walk_play(test, "ZI!y"));
    CHECK(test, walk_play(test, "ZIB!y"));
    CHECK_EQ_U64(test, walk_now()->message_count, 1);
    CHECK(test, !walk_play(test, "ZIB!y!y"));
    CHECK(test, walk_play(test, "ZIB!y!H!X"));
    CHECK(test, walk_play(test, "ZIB!yA"));
    CHECK_EQ_U64(test, walk_now()->message_count, 1);
}

static void t_walk_a_setting_that_another_takes_back_is_not_played(ctest_t *test) {
    CHECK(test, walk_play(test, "Z!q"));
    CHECK(test, !walk_play(test, "Z!q!m"));
    CHECK(test, !walk_play(test, "Z!f!e"));
    CHECK(test, !walk_play(test, "Z!z!Z"));
    CHECK(test, !walk_play(test, "Z!1!2"));
    CHECK(test, !walk_play(test, "Z!Em"));
}

static void t_walk_a_quiet_day_may_be_chosen(ctest_t *test) {
    static const struct {
        const char *story;
        bool is_held;
    } STORIES[] = {{"Z!dL", false}, {"Z!qL", false}, {"ZL!d", true}, {"ZL!q", true}, {"Z!qL!q!q", true}, {"Z!qL!o", true}};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index].story));
        walk_pass(walk_now()->planned_utc > walk_clock() ? (uint32_t)(walk_now()->planned_utc - walk_clock()) : 0u);
        CHECK_EQ_U64(test, walk_is_held(), STORIES[index].is_held);
        if (!STORIES[index].is_held) CHECK(test, walk_is_clean(test, STORIES[index].story));
    }
}

static void t_walk_a_notice_may_last_only_where_simple_cannot_end_it(ctest_t *test) {
    CHECK(test, walk_notice_lasts("alert do=correct it there by hand; this notice stays until the event is over"));
    CHECK(test, !walk_notice_lasts("alert do=correct it there by hand"));
    CHECK(test, walk_play(test, "leaV") && walk_may_leave_a_notice());
    CHECK(test, walk_play(test, "lC") && walk_may_leave_a_notice());
    CHECK(test, walk_play(test, "lea") && !walk_may_leave_a_notice());
    CHECK(test, walk_play(test, "leaVw") && !walk_may_leave_a_notice());
    CHECK(test, walk_play(test, "nleaV") && !walk_may_leave_a_notice());
}

static void t_walk_a_word_to_the_staff_is_not_the_post(ctest_t *test) {
    CHECK(test, walk_play(test, "l!N"));
    walk_run();
    CHECK_EQ_U64(test, walk_online(), 1);
    CHECK_EQ_U64(test, walk_now()->call.is_open, 0);
    CHECK_EQ_U64(test, walk_now()->finding_count, 0);
}

static void t_walk_a_start_that_does_not_arrive_is_not_played(ctest_t *test) {
    walk_expect_rights(EDITORIAL_CHAN_CAN_EDIT);
    CHECK(test, !walk_play(test, ""));
    CHECK(test, !walk_play(test, "l"));
    CHECK_EQ_U64(test, walk_judge(test, "Z")->is_played, 0);
    CHECK_EQ_U64(test, walk_judge(test, "Z")->missed, WALK_START);
    walk_expect_rights(EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    CHECK(test, walk_play(test, "l"));
    CHECK_EQ_U64(test, walk_judge(test, "l")->missed, 0);
    CHECK_EQ_U64(test, walk_judge(test, "ll")->missed, 0);
}

static void t_walk_a_setting_lost_in_a_restart_is_a_finding(ctest_t *test) {
    CHECK(test, walk_play(test, "lS"));
    CHECK_EQ_U64(test, walk_now()->finding_count, 0);
    walk_now()->flags = EDITORIAL_CHAN_CAN_EDIT;
    CHECK(test, walk_act(test, 'S'));
    CHECK_EQ_U64(test, walk_now()->finding_count, 1);
    CHECK_EQ_U64(test, walk_now()->findings[0].rule, WALK_RULE_RESTART);
    CHECK(test, !walk_act(test, 'V'));
    CHECK_EQ_U64(test, walk_now()->missed, 'V');
}

CTEST_SUITE("posting_walk_batch",
            {"post_planned_for_later", t_walk_from_a_post_planned_for_later},
            {"full_week", t_walk_from_a_full_week},
            {"live_post_of_an_open_week", t_walk_from_a_live_post_of_an_open_week},
            {"week_that_went_out", t_walk_from_a_week_that_went_out},
            {"a_text_that_is_only_written_takes_no_withdrawal_back", t_walk_a_text_that_is_only_written_takes_no_withdrawal_back},
            {"a_person_posts_the_pack", t_walk_a_person_posts_the_pack},
            {"a_person_skips_the_pack", t_walk_a_person_skips_the_pack},
            {"a_pack_nobody_wants_is_a_finding", t_walk_a_pack_nobody_wants_is_a_finding},
            {"a_plan_that_lies_ahead_may_go_out_after_the_switch", t_walk_a_plan_that_lies_ahead_may_go_out_after_the_switch},
            {"the_switch_names_what_goes_out", t_walk_the_switch_names_what_goes_out},
            {"an_opened_pack_sends_nothing_after_the_switch", t_walk_an_opened_pack_sends_nothing_after_the_switch},
            {"a_rejected_text_gives_the_yes_before_back", t_walk_a_rejected_text_gives_the_yes_before_back},
            {"every_setting_of_a_channel_arrives", t_walk_every_setting_of_a_channel_arrives},
            {"a_held_post_that_goes_out_is_a_finding", t_walk_a_held_post_that_goes_out_is_a_finding},
            {"every_setting_arrives", t_walk_every_setting_arrives},
            {"every_other_setting_arrives", t_walk_every_other_setting_arrives},
            {"the_two_sides_of_a_switch_may_differ", t_walk_the_two_sides_of_a_switch_may_differ},
            {"a_pack_that_was_posted_is_online_once", t_walk_a_pack_that_was_posted_is_online_once},
            {"a_setting_that_another_takes_back_is_not_played", t_walk_a_setting_that_another_takes_back_is_not_played},
            {"a_quiet_day_may_be_chosen", t_walk_a_quiet_day_may_be_chosen},
            {"a_notice_may_last_only_where_simple_cannot_end_it", t_walk_a_notice_may_last_only_where_simple_cannot_end_it},
            {"a_word_to_the_staff_is_not_the_post", t_walk_a_word_to_the_staff_is_not_the_post},
            {"a_setting_that_does_not_arrive_is_not_played", t_walk_a_setting_that_does_not_arrive_is_not_played},
            {"a_start_that_does_not_arrive_is_not_played", t_walk_a_start_that_does_not_arrive_is_not_played},
            {"a_setting_lost_in_a_restart_is_a_finding", t_walk_a_setting_lost_in_a_restart_is_a_finding})
