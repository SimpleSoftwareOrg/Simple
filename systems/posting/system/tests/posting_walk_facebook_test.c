#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_walk_rules.h"

static const char WALK_ACTS_THERE[] = "clfxyvbaerwpmRHPkzCDTOSYEM";
static const char WALK_ACTS_BUT_A_MATCH[] = "clfxyvbaerwpmRHPkzCDTOSYE";

static void t_facebook_from_a_live_post(ctest_t *test) {
    walk_acts_from(test, "4l", WALK_ACTS_THERE);
}

static void t_facebook_from_a_corrected_post(ctest_t *test) {
    walk_acts_from(test, "4leal", WALK_ACTS_THERE);
}

static void t_facebook_from_a_lost_deletion(ctest_t *test) {
    walk_acts_from(test, "4lwx", WALK_ACTS_THERE);
}

static void t_facebook_from_a_lost_send(ctest_t *test) {
    walk_acts_from(test, "4x", WALK_ACTS_BUT_A_MATCH);
}

static void t_facebook_from_a_lost_send_that_arrived(ctest_t *test) {
    walk_acts_from(test, "4y", WALK_ACTS_THERE);
}

static void t_facebook_of_two_that_fit_none_is_taken(ctest_t *test) {
    static const char *const STORIES[] = {"4yMwl", "4yMkl", "4yMzl", "4yMwf", "4yMwx", "4yMeal", "4yMTl"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_is_clean(test, STORIES[index]));
        walk_settle(test);
        CHECK_EQ_U64(test, walk_online(), 2);
        CHECK(test, approval_kit_says(" action=resolve "));
    }
}

static void t_facebook_a_message_is_found_by_its_whole_name(ctest_t *test) {
    CHECK(test, walk_is_clean(test, "4lwf"));
    CHECK_EQ_U64(test, walk_number_of("100000000001_42 channel=4"), 42);
    CHECK_EQ_U64(test, walk_number_of("42"), 42);
}

CTEST_SUITE("posting_walk_facebook",
            {"live_post", t_facebook_from_a_live_post},
            {"corrected_post", t_facebook_from_a_corrected_post},
            {"a_message_is_found_by_its_whole_name", t_facebook_a_message_is_found_by_its_whole_name},
            {"lost_deletion", t_facebook_from_a_lost_deletion},
            {"of_two_that_fit_none_is_taken", t_facebook_of_two_that_fit_none_is_taken},
            {"lost_send", t_facebook_from_a_lost_send},
            {"lost_send_that_arrived", t_facebook_from_a_lost_send_that_arrived})
