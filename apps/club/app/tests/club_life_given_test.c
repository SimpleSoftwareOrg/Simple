#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { GIVEN_SETTLE_S = 300, GIVEN_LONG_S = 2700, GIVEN_STEPS = 5 };

typedef struct given_case {
    uint8_t channel;
    const char *number;
} given_case;

static bool given_bring(const given_case *story) {
    if (!club_life_twins_open(story->channel) || !club_life_twins_last_week()) return false;
    club_life_google.lose_posts = 1;
    club_life_google.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_facebook.lose_posts = 1;
    club_life_facebook.late_looks = CLUB_LIFE_GOOGLE_ALL;
    if (!club_life_twins_plan(CLUB_LIFE_THIS_WEEK) || !club_life_pass(GIVEN_LONG_S)) return false;
    club_life_twins_well();
    if (!club_life_twins_move(CLUB_LIFE_THIS_WEEK) || !club_life_pass(GIVEN_SETTLE_S)) return false;
    return club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 1u;
}

static void given_ends_well(ctest_t *test) {
    CHECK(test, club_life_advice_follow_all(GIVEN_STEPS, false));
    CHECK(test, club_life_twins_restart() && club_life_pass(GIVEN_LONG_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
    CHECK_EQ_U64(test, club_life_advice_open(), 0);
}

static void given_right(ctest_t *test, const given_case *story) {
    CHECK(test, given_bring(story));
    CHECK(test, club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", story->number));
    given_ends_well(test);
    CHECK_EQ_U64(test, club_life_google.posts + club_life_facebook.posts, 2);
    CHECK_EQ_U64(test, club_life_google.edits + club_life_facebook.edits, 1);
}

static void given_mistyped(ctest_t *test, const given_case *story) {
    CHECK(test, given_bring(story));
    CHECK(test, club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", story->number));
    CHECK(test, club_life_advice_follow_all(GIVEN_STEPS, true));
    CHECK(test, club_life_twins_restart() && club_life_pass(GIVEN_LONG_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
    CHECK_EQ_U64(test, club_life_advice_open(), 0);
}

static void given_of_another_post(ctest_t *test, const given_case *story) {
    CHECK(test, given_bring(story));
    CHECK(test, !club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", story->number));
    given_ends_well(test);
}

static void club_life_given_google_the_right_number_is_replaced_in_place(ctest_t *test) {
    static const given_case story = {CLUB_LIFE_TWINS_GOOGLE, ",\"message\":\"live2\""};
    given_right(test, &story);
}

static void club_life_given_google_a_mistyped_number_has_a_way_out(ctest_t *test) {
    static const given_case story = {CLUB_LIFE_TWINS_GOOGLE, ",\"message\":\"live9\""};
    given_mistyped(test, &story);
}

static void club_life_given_google_the_number_of_another_post_is_refused(ctest_t *test) {
    static const given_case story = {CLUB_LIFE_TWINS_GOOGLE, ",\"message\":\"live1\""};
    given_of_another_post(test, &story);
}

static void club_life_given_facebook_the_right_number_is_replaced_in_place(ctest_t *test) {
    static const given_case story = {CLUB_LIFE_TWINS_FACEBOOK, ",\"message\":\"300003_9002\""};
    given_right(test, &story);
}

static void club_life_given_facebook_a_mistyped_number_has_a_way_out(ctest_t *test) {
    static const given_case story = {CLUB_LIFE_TWINS_FACEBOOK, ",\"message\":\"300003_9099\""};
    given_mistyped(test, &story);
}

static void club_life_given_facebook_the_number_of_another_post_is_refused(ctest_t *test) {
    static const given_case story = {CLUB_LIFE_TWINS_FACEBOOK, ",\"message\":\"300003_9001\""};
    given_of_another_post(test, &story);
}

CTEST_SUITE("club_life_given",
            {"google_the_right_number_is_replaced_in_place", club_life_given_google_the_right_number_is_replaced_in_place},
            {"google_a_mistyped_number_has_a_way_out", club_life_given_google_a_mistyped_number_has_a_way_out},
            {"google_the_number_of_another_post_is_refused", club_life_given_google_the_number_of_another_post_is_refused},
            {"facebook_the_right_number_is_replaced_in_place", club_life_given_facebook_the_right_number_is_replaced_in_place},
            {"facebook_a_mistyped_number_has_a_way_out", club_life_given_facebook_a_mistyped_number_has_a_way_out},
            {"facebook_the_number_of_another_post_is_refused", club_life_given_facebook_the_number_of_another_post_is_refused})
