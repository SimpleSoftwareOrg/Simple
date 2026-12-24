#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_walk_rules.h"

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
    CHECK(test, !walk_play(test, "nlVweapl"));
    CHECK(test, walk_play(test, "nlVwea") && !walk_act(test, 'p'));
    CHECK(test, strstr(approval_kit_reply(), "Not planned: the old post was withdrawn") != NULL);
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

CTEST_SUITE("posting_walk_first",
            {"two_live_posts_on_two_channels", t_walk_from_two_live_posts_on_two_channels},
            {"two_corrected_channels", t_walk_from_two_corrected_channels},
            {"two_weeks_that_went_out", t_walk_from_two_weeks_that_went_out},
            {"one_channel_leaves_the_other_alone", t_walk_one_channel_leaves_the_other_alone},
            {"a_destination_that_is_set_again_sends_once", t_walk_a_destination_that_is_set_again_sends_once},
            {"a_changed_destination_hides_no_fault", t_walk_a_changed_destination_hides_no_fault},
            {"no_row_may_ask_to_remove_a_wanted_post", t_walk_no_row_may_ask_to_remove_a_wanted_post},
            {"a_wrong_answer_hides_no_fault_of_the_other_channel", t_walk_a_wrong_answer_hides_no_fault_of_the_other_channel},
            {"a_wrong_answer_deletes_nothing", t_walk_a_wrong_answer_deletes_nothing})
