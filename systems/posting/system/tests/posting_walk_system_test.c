#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_walk_rules.h"

static const char WALK_ACTS[] = "clfxyvbaerwpmRHPkzCDTOSYE";

static void walk_every_act_from(ctest_t *test, const char *start) {
    walk_acts_from(test, start, WALK_ACTS);
}

static void t_walk_from_a_planned_post(ctest_t *test) {
    walk_every_act_from(test, "");
}

static void t_walk_from_a_live_post(ctest_t *test) {
    walk_every_act_from(test, "l");
}

static void t_walk_from_an_approved_correction(ctest_t *test) {
    walk_every_act_from(test, "lea");
}

static void t_walk_from_a_corrected_post(ctest_t *test) {
    walk_every_act_from(test, "leal");
}

static void t_walk_from_a_refused_correction(ctest_t *test) {
    walk_every_act_from(test, "leaf");
}

static void t_walk_from_a_refused_deletion(ctest_t *test) {
    walk_every_act_from(test, "lwf");
}

static void t_walk_from_a_lost_deletion(ctest_t *test) {
    walk_every_act_from(test, "lwx");
}

static void t_walk_from_a_lost_send(ctest_t *test) {
    walk_every_act_from(test, "x");
}

static void t_walk_from_a_lost_send_that_arrived(ctest_t *test) {
    walk_every_act_from(test, "y");
}

static void t_walk_from_a_planned_post_without_an_event(ctest_t *test) {
    walk_every_act_from(test, "n");
}

static void t_walk_from_a_live_post_without_an_event(ctest_t *test) {
    walk_every_act_from(test, "nl");
}

static void t_walk_from_a_corrected_post_without_an_event(ctest_t *test) {
    walk_every_act_from(test, "nleal");
}

static void t_walk_from_a_post_written_by_hand(ctest_t *test) {
    walk_every_act_from(test, "h");
}

static void t_walk_two_corrections_ask_for_one_deletion(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "leacea"));
    CHECK(test, walk_is_clean(test, "hleacea"));
}

static void t_walk_an_open_answer_is_never_nothing_to_do(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "yTR"));
    CHECK(test, walk_is_clean(test, "xmT"));
}

static void t_walk_a_hidden_event_deletes_nothing(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "cH"));
    CHECK(test, walk_is_clean(test, "lH"));
}

static void t_walk_from_a_restart_while_a_send_is_under_way(ctest_t *test) {
    walk_every_act_from(test, "cS");
}

static void t_walk_a_send_under_way_is_no_deletion(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "cY"));
    CHECK(test, walk_is_clean(test, "hcS"));
    CHECK(test, walk_is_clean(test, "ncS"));
}

static void t_walk_an_old_hash_approves_nothing_else(ctest_t *test) {
    CHECK(test, !walk_is_clean(test, "levCb"));
    CHECK(test, !walk_is_clean(test, "hlevRb"));
}

static void t_walk_a_rejected_correction_can_be_withdrawn(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "ler"));
    CHECK(test, walk_is_clean(test, "lRr"));
}

static void t_walk_a_lost_correction_ends_with_its_message(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "leaxw"));
    CHECK(test, walk_is_clean(test, "leaceax"));
    CHECK(test, walk_is_clean(test, "hleacexa"));
}

static void t_walk_a_withdrawal_stays_wanted(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "leacwel"));
    CHECK(test, walk_is_clean(test, "hleacwle"));
    CHECK(test, walk_is_clean(test, "leackel"));
}

static void t_walk_no_second_post_goes_out_beside_a_live_one(ctest_t *test) {
    static const char *const STORIES[] = {"leCa", "hleCa", "nleCa", "lCRa", "lCma", "leaceCa"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
}

static void t_walk_no_row_takes_down_a_good_live_post(ctest_t *test) {
    static const char *const STORIES[] = {"leCaT", "hleCaT", "leaCT", "leaCO", "lDwe", "nlDwe", "lDwea", "leC"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
}

static void t_walk_the_week_sends_nothing_beside_a_live_post(ctest_t *test) {
    static const char *const STORIES[] = {"WpleC", "WplCR", "WpleCa"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) CHECK(test, walk_is_clean(test, STORIES[index]));
}

static void t_walk_a_message_that_stays_is_told_after_every_withdrawal(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "lkDe"));
    CHECK(test, walk_is_clean(test, "lwDe"));
    CHECK(test, walk_is_clean(test, "lwfDe"));
    CHECK(test, walk_is_clean(test, "lwfek"));
    CHECK(test, walk_is_clean(test, "lwferk"));
    CHECK(test, walk_is_clean(test, "lwfeHk"));
    CHECK(test, walk_is_clean(test, "lwfHP"));
}

static void t_walk_a_hidden_event_is_told_while_its_post_is_online(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "lHe"));
    CHECK(test, walk_is_clean(test, "hlHe"));
    CHECK(test, walk_is_clean(test, "leHa"));
    CHECK(test, walk_is_clean(test, "lHPH"));
}

static void t_walk_an_event_shown_again_asks_for_no_withdrawal(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "hlHP"));
    CHECK(test, walk_is_clean(test, "hcHlP"));
    CHECK(test, walk_is_clean(test, "lmHP"));
    CHECK(test, walk_is_clean(test, "lRHP"));
}

static void t_walk_a_withdrawal_that_simple_forgets_is_a_finding(ctest_t *test) {
    static const char *const STARTS[] = {"", "n", "h", "Z"};
    for (size_t index = 0; index < sizeof STARTS / sizeof STARTS[0]; index++) {
        CHECK(test, walk_play(test, STARTS[index]));
        walk_take_back();
        walk_run();
        if (walk_now()->call.is_open == 0) (void)walk_week_goes_out(test);
        walk_run();
        CHECK_EQ_U64(test, walk_now()->finding_count, 1);
        CHECK_EQ_U64(test, walk_now()->findings[0].rule, WALK_RULE_WITHDRAW);
    }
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

CTEST_SUITE("posting_walk_system",
            {"planned_post", t_walk_from_a_planned_post},
            {"live_post", t_walk_from_a_live_post},
            {"approved_correction", t_walk_from_an_approved_correction},
            {"corrected_post", t_walk_from_a_corrected_post},
            {"refused_correction", t_walk_from_a_refused_correction},
            {"refused_deletion", t_walk_from_a_refused_deletion},
            {"lost_deletion", t_walk_from_a_lost_deletion},
            {"lost_send", t_walk_from_a_lost_send},
            {"lost_send_that_arrived", t_walk_from_a_lost_send_that_arrived},
            {"planned_post_without_an_event", t_walk_from_a_planned_post_without_an_event},
            {"live_post_without_an_event", t_walk_from_a_live_post_without_an_event},
            {"corrected_post_without_an_event", t_walk_from_a_corrected_post_without_an_event},
            {"post_written_by_hand", t_walk_from_a_post_written_by_hand},
            {"two_corrections_ask_for_one_deletion", t_walk_two_corrections_ask_for_one_deletion},
            {"an_open_answer_is_never_nothing_to_do", t_walk_an_open_answer_is_never_nothing_to_do},
            {"a_hidden_event_deletes_nothing", t_walk_a_hidden_event_deletes_nothing},
            {"a_restart_while_a_send_is_under_way", t_walk_from_a_restart_while_a_send_is_under_way},
            {"a_send_under_way_is_no_deletion", t_walk_a_send_under_way_is_no_deletion},
            {"an_old_hash_approves_nothing_else", t_walk_an_old_hash_approves_nothing_else},
            {"a_rejected_correction_can_be_withdrawn", t_walk_a_rejected_correction_can_be_withdrawn},
            {"a_lost_correction_ends_with_its_message", t_walk_a_lost_correction_ends_with_its_message},
            {"a_withdrawal_stays_wanted", t_walk_a_withdrawal_stays_wanted},
            {"no_second_post_goes_out_beside_a_live_one", t_walk_no_second_post_goes_out_beside_a_live_one},
            {"the_week_sends_nothing_beside_a_live_post", t_walk_the_week_sends_nothing_beside_a_live_post},
            {"no_row_takes_down_a_good_live_post", t_walk_no_row_takes_down_a_good_live_post},
            {"a_message_that_stays_is_told_after_every_withdrawal", t_walk_a_message_that_stays_is_told_after_every_withdrawal},
            {"a_hidden_event_is_told_while_its_post_is_online", t_walk_a_hidden_event_is_told_while_its_post_is_online},
            {"a_withdrawal_that_simple_forgets_is_a_finding", t_walk_a_withdrawal_that_simple_forgets_is_a_finding},
            {"an_event_shown_again_asks_for_no_withdrawal", t_walk_an_event_shown_again_asks_for_no_withdrawal},
            {"a_rejected_text_gives_the_yes_before_back", t_walk_a_rejected_text_gives_the_yes_before_back},
            {"a_person_posts_the_pack", t_walk_a_person_posts_the_pack},
            {"a_plan_that_lies_ahead_may_go_out_after_the_switch", t_walk_a_plan_that_lies_ahead_may_go_out_after_the_switch},
            {"the_switch_names_what_goes_out", t_walk_the_switch_names_what_goes_out},
            {"an_opened_pack_sends_nothing_after_the_switch", t_walk_an_opened_pack_sends_nothing_after_the_switch},
            {"a_person_skips_the_pack", t_walk_a_person_skips_the_pack},
            {"a_pack_nobody_wants_is_a_finding", t_walk_a_pack_nobody_wants_is_a_finding})
