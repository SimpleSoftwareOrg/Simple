#include "ctest/ctest.h"
#include "systems/posting/system/walks/tests/posting_walk_rules.h"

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
    walk_acts_from(test, "4y", WALK_ACTS_BUT_A_MATCH);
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
            {"lost_send", t_facebook_from_a_lost_send},
            {"lost_send_that_arrived", t_facebook_from_a_lost_send_that_arrived})
