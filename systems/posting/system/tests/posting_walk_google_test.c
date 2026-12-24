#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_walk_rules.h"

static const char WALK_ACTS_THERE[] = "clfxyvbaerwpmRHPkzCDTOSYEM";
static const char WALK_ACTS_BUT_A_MATCH[] = "clfxyvbaerwpmRHPkzCDTOSYE";

static void t_google_from_a_live_post(ctest_t *test) {
    walk_acts_from(test, "3l", WALK_ACTS_THERE);
}

static void t_google_from_a_corrected_post(ctest_t *test) {
    walk_acts_from(test, "3leal", WALK_ACTS_THERE);
}

static void t_google_from_a_lost_deletion(ctest_t *test) {
    walk_acts_from(test, "3lwx", WALK_ACTS_THERE);
}

static void t_google_from_a_lost_send(ctest_t *test) {
    walk_acts_from(test, "3x", WALK_ACTS_BUT_A_MATCH);
}

static void t_google_from_a_lost_send_that_arrived(ctest_t *test) {
    walk_acts_from(test, "3y", WALK_ACTS_THERE);
}

static void t_google_of_two_that_fit_none_is_taken(ctest_t *test) {
    static const char *const STORIES[] = {"3yMwl", "3yMkl", "3yMzl", "3yMwf", "3yMwx", "3yMeal", "3yMTl"};
    for (size_t index = 0; index < sizeof STORIES / sizeof STORIES[0]; index++) {
        CHECK(test, walk_is_clean(test, STORIES[index]));
        walk_settle(test);
        CHECK_EQ_U64(test, walk_online(), 2);
        CHECK(test, approval_kit_says(" action=resolve "));
    }
}

CTEST_SUITE("posting_walk_google",
            {"live_post", t_google_from_a_live_post},
            {"corrected_post", t_google_from_a_corrected_post},
            {"lost_deletion", t_google_from_a_lost_deletion},
            {"of_two_that_fit_none_is_taken", t_google_of_two_that_fit_none_is_taken},
            {"lost_send", t_google_from_a_lost_send},
            {"lost_send_that_arrived", t_google_from_a_lost_send_that_arrived})
