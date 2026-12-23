#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { DATED_JUST_SENT_S = 125, DATED_LONG_S = 2700, DATED_STEPS = 5 };

static const char dated_google[] =
    "\"action\":\"rule_set\",\"kind\":\"route_form\",\"route_id\":3,\"channel\":3,\"parts\":[\"title\",\"date\",\"lineup\"],"
    "\"date_style\":\"short\",\"image_max\":1,\"variants\":[\"cover\"]";
static const char dated_facebook[] =
    "\"action\":\"rule_set\",\"kind\":\"route_form\",\"route_id\":4,\"channel\":4,\"parts\":[\"title\",\"date\",\"lineup\"],"
    "\"date_style\":\"short\",\"image_max\":1,\"variants\":[\"cover\"]";

static uint32_t dated_posts(void) {
    return club_life_google.posts + club_life_facebook.posts;
}

static void dated_bring(ctest_t *test, uint8_t channel, const char *form) {
    CHECK(test, club_life_twins_open(channel));
    CHECK(test, club_life_call("posting", form) && club_life_pass(DATED_LONG_S));
    club_life_google.lose_posts = 1;
    club_life_google.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_facebook.lose_posts = 1;
    club_life_facebook.late_looks = CLUB_LIFE_GOOGLE_ALL;
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(DATED_JUST_SENT_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK(test, !club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live"));
    CHECK(test, club_life_twins_move(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_MINUTE_S));
    CHECK(test, !club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live"));
}

static void dated_ends_well(ctest_t *test) {
    CHECK_EQ_U64(test, dated_posts(), 1);
    CHECK(test, club_life_advice_follow_all(DATED_STEPS, false));
    CHECK(test, club_life_twins_restart() && club_life_pass(DATED_LONG_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK_EQ_U64(test, club_life_advice_open(), 0);
}

static void dated_is_found(ctest_t *test, uint8_t channel, const char *form) {
    dated_bring(test, channel, form);
    club_life_twins_well();
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live"));
    dated_ends_well(test);
}

static void dated_is_asked(ctest_t *test, uint8_t channel, const char *form) {
    dated_bring(test, channel, form);
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S * 2u));
    CHECK(test, club_life_advice_names(CLUB_LIFE_THIS_WEEK));
    club_life_twins_well();
    dated_ends_well(test);
}

static void club_life_moved_dated_google_is_found(ctest_t *test) {
    dated_is_found(test, CLUB_LIFE_TWINS_GOOGLE, dated_google);
}

static void club_life_moved_dated_google_a_person_is_asked(ctest_t *test) {
    dated_is_asked(test, CLUB_LIFE_TWINS_GOOGLE, dated_google);
}

static void club_life_moved_dated_facebook_is_found(ctest_t *test) {
    dated_is_found(test, CLUB_LIFE_TWINS_FACEBOOK, dated_facebook);
}

static void club_life_moved_dated_facebook_a_person_is_asked(ctest_t *test) {
    dated_is_asked(test, CLUB_LIFE_TWINS_FACEBOOK, dated_facebook);
}

CTEST_SUITE("club_life_moved_dated",
            {"google_is_found", club_life_moved_dated_google_is_found},
            {"google_a_person_is_asked", club_life_moved_dated_google_a_person_is_asked},
            {"facebook_is_found", club_life_moved_dated_facebook_is_found},
            {"facebook_a_person_is_asked", club_life_moved_dated_facebook_a_person_is_asked})
