#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

static const char WALK_TWO_CHANNEL_ACTS[] = "clfxyvbaerwpCDTSYtjigo";

static void walk_each_is_clean(ctest_t *test, const char *const *stories, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK(test, walk_is_clean(test, stories[index]));
}

static void t_walk_from_two_live_posts_on_two_channels(ctest_t *test) {
    walk_acts_from(test, "2nltt", WALK_TWO_CHANNEL_ACTS);
}

static void t_walk_from_two_corrected_channels(ctest_t *test) {
    walk_acts_from(test, "2nltteal", WALK_TWO_CHANNEL_ACTS);
}

static void t_walk_from_two_weeks_that_went_out(ctest_t *test) {
    walk_acts_from(test, "2QtNBlt", WALK_TWO_CHANNEL_ACTS);
}

static void t_walk_one_channel_leaves_the_other_alone(ctest_t *test) {
    static const char *const STORIES[] = {"2ntl", "2nlttj", "2nlttjt", "2nlttw", "2nltti", "2nltgt", "2nlto", "2nloto", "2Qtpl"};
    walk_each_is_clean(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_walk_a_wrong_answer_deletes_nothing(ctest_t *test) {
    static const char *const STORIES[] = {"nxu", "nyu", "nleaxu", "nleayu", "Qpxu", "2nxttu"};
    walk_each_is_clean(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
    CHECK_EQ_U64(test, walk_judge(test, "nyu")->is_half_judged, 1);
    CHECK_EQ_U64(test, walk_judge(test, "ny")->is_half_judged, 0);
}

static bool walk_sees(ctest_t *test, uint32_t rule, const char *words) {
    const walk_verdict *seen = walk_judge_from_here(test);
    for (uint32_t index = 0; index < seen->count; index++) {
        if (seen->found[index].rule == rule && strstr(seen->found[index].words, words) != NULL) return true;
    }
    return false;
}

static void t_walk_a_changed_destination_hides_no_fault(ctest_t *test) {
    static const char *const STORIES[] = {"nl", "nlV", "nlVd", "nlVV"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        walk_take_back();
        CHECK(test, walk_sees(test, WALK_RULE_LOST_POST, "no alert says how to end it"));
    }
    CHECK(test, walk_is_clean(test, "nlwVea"));
}

static void t_walk_no_row_may_ask_to_remove_a_wanted_post(ctest_t *test) {
    static const char *const STORIES[] = {"nlwf", "nlVw", "lVweaR", "lVweam", "nlVwea"};
    walk_each_is_clean(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
    CHECK(test, walk_play(test, "nlwf"));
    walk_now()->is_withdrawn = 0;
    walk_now()->messages[0].is_taken_back = 0;
    CHECK(test, walk_sees(test, WALK_RULE_LOST_POST, "a wanted post is to be removed by hand"));
}

static void t_walk_a_wrong_answer_hides_no_fault_of_the_other_channel(ctest_t *test) {
    static const char *const STORIES[] = {"2nxtt", "2nxttu"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]));
        walk_now()->twin.is_withdrawn = 1;
        CHECK(test, walk_sees(test, WALK_RULE_LOST_POST, "is withdrawn and online"));
    }
}

static void t_walk_a_destination_that_is_set_again_sends_once(ctest_t *test) {
    static const char *const STORIES[] = {"ndU", "ndGU", "ndSU", "nVdU", "nV", "nVV", "QdBU", "QdUB"};
    walk_each_is_clean(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_walk_a_withdrawal_is_no_proof_that_the_post_is_gone(ctest_t *test) {
    static const char *const STORIES[] = {"lCDwea", "nlCDwea", "hlCDwea", "lCDwTe", "lCDw", "lweax", "leacwleax", "lwx", "lDwek"};
    walk_each_is_clean(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_walk_nothing_goes_out_while_a_deletion_is_not_proven(ctest_t *test) {
    static const char *const STORIES[] = {"lwDea", "leacwlexa", "lwea", "nlweax", "hlwDea", "lwcfea", "nlwcfea", "hlwcfea",
                                          "leaclwcfea", "nlwx", "nlwy", "nlwfDea", "lwfeaDwea", "nlwfeaDwea", "lweaxDw", "nlwfea",
                                          "nlwex", "2nlttwex", "2nlttwfea"};
    walk_each_is_clean(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_walk_a_post_withdrawn_on_its_way_goes_before_the_new_text(ctest_t *test) {
    static const char *const STORIES[] = {"cwea", "ncwea", "cweal", "ncwealcl", "ncwealclp", "ncweafp", "ncweax", "cweaC", "ncweCa", "ncwealcD", "QBcwea",
                                          "cweCa", "ncweaC", "cweavC", "ncwyueap", "lwfek", "lwfeHk"};
    walk_each_is_clean(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_walk_no_plan_is_taken_while_the_old_post_may_be_online(ctest_t *test) {
    static const char *const STORIES[] = {"lwea", "nlwea", "nclwDea", "cwea", "ncwea", "nlwcfea", "lwcfea", "nlweax", "2nlttwea", "cweDa"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index]) && !walk_act(test, 'p'));
        CHECK(test, approval_kit_says("it is not certain yet that it is gone, so the new text is not sent."));
        CHECK_EQ_U64(test, walk_now()->finding_count, 0);
    }
}

static void t_walk_the_row_says_what_a_new_text_waits_for(ctest_t *test) {
    static const char *const STORIES[][2] = {{"cwea", " action=show do=nothing, the old post may still go out and is deleted first;"},
                                             {"nlwea", " action=show do=nothing, the old message is deleted first; after that the new text can be planned"},
                                             {"nlwfea", " action=resolve pub_id="}};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_play(test, STORIES[index][0]) && approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
        CHECK(test, approval_kit_says(STORIES[index][1]));
    }
}

static void t_walk_a_post_withdrawn_before_its_call_holds_nothing_back(ctest_t *test) {
    static const char *const STORIES[] = {"weap", "nweap", "hweap", "Zweap", "Qweap"};
    walk_each_is_clean(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

static void t_walk_the_week_waits_for_a_proven_deletion(ctest_t *test) {
    static const char *const STORIES[] = {"WplweaxB",  "WplwDeaB", "WplwcfeaB", "WplweaB", "WplweaxN",
                                          "WplwcfeaN", "Qplwfe",   "Qplwfea",   "Qplwx",   "QplwfeaN"};
    walk_each_is_clean(test, STORIES, sizeof STORIES / sizeof STORIES[0]);
}

CTEST_SUITE("posting_walk_first",
            {"two_live_posts_on_two_channels", t_walk_from_two_live_posts_on_two_channels},
            {"two_corrected_channels", t_walk_from_two_corrected_channels},
            {"two_weeks_that_went_out", t_walk_from_two_weeks_that_went_out},
            {"one_channel_leaves_the_other_alone", t_walk_one_channel_leaves_the_other_alone},
            {"a_destination_that_is_set_again_sends_once", t_walk_a_destination_that_is_set_again_sends_once},
            {"a_changed_destination_hides_no_fault", t_walk_a_changed_destination_hides_no_fault},
            {"no_row_may_ask_to_remove_a_wanted_post", t_walk_no_row_may_ask_to_remove_a_wanted_post},
            {"a_wrong_answer_hides_no_fault_of_the_other_channel", t_walk_a_wrong_answer_hides_no_fault_of_the_other_channel},
            {"a_wrong_answer_deletes_nothing", t_walk_a_wrong_answer_deletes_nothing},
            {"a_withdrawal_is_no_proof_that_the_post_is_gone", t_walk_a_withdrawal_is_no_proof_that_the_post_is_gone},
            {"nothing_goes_out_while_a_deletion_is_not_proven", t_walk_nothing_goes_out_while_a_deletion_is_not_proven},
            {"a_post_withdrawn_on_its_way_goes_before_the_new_text", t_walk_a_post_withdrawn_on_its_way_goes_before_the_new_text},
            {"no_plan_is_taken_while_the_old_post_may_be_online", t_walk_no_plan_is_taken_while_the_old_post_may_be_online},
            {"the_row_says_what_a_new_text_waits_for", t_walk_the_row_says_what_a_new_text_waits_for},
            {"a_post_withdrawn_before_its_call_holds_nothing_back", t_walk_a_post_withdrawn_before_its_call_holds_nothing_back},
            {"the_week_waits_for_a_proven_deletion", t_walk_the_week_waits_for_a_proven_deletion})
