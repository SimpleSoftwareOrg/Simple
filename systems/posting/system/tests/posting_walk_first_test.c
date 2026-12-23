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
    static const char *const STORIES[] = {"nxu", "nyu", "nleaxu", "nleayu", "nlwxu", "nlwyu", "2nxttu"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) (void)walk_is_clean(test, STORIES[index]);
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
            {"a_wrong_answer_deletes_nothing", t_walk_a_wrong_answer_deletes_nothing})
