#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { AFTER_MINUTES_S = 240 };

static void after_sent(ctest_t *test, const char *state) {
    CHECK(test, club_life_twins_open(CLUB_LIFE_TWINS_GOOGLE) && club_life_twins_last_week());
    club_life_google.new_state = state;
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(AFTER_MINUTES_S));
    CHECK_EQ_U64(test, club_life_google.posts, 2);
    club_life_twins_well();
}

static void after_sent_again(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    CHECK(test, club_life_twins_again(CLUB_LIFE_THIS_WEEK, "Better words for Band 02"));
    CHECK(test, club_life_twins_restart() && club_life_pass(AFTER_MINUTES_S));
    CHECK_EQ_U64(test, club_life_google.posts, 3);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
}

static void club_life_google_after_a_rejected_post_is_corrected_and_sent(ctest_t *test) {
    after_sent(test, "REJECTED");
    CHECK(test, club_life_twins_restart() && club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK_EQ_U64(test, club_life_google.posts, 2);
    CHECK_EQ_U64(test, club_life_twins_rows("waiting", "state=failed"), 1);
    after_sent_again(test);
}

static void club_life_google_after_a_post_somebody_deleted_is_sent_again(ctest_t *test) {
    after_sent(test, "LIVE");
    club_life_google.made[1].gone = true;
    CHECK(test, club_life_pass(CLUB_LIFE_DAY_S));
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state: gone"));
    CHECK_EQ_U64(test, club_life_google.posts, 2);
    after_sent_again(test);
}

CTEST_SUITE("club_life_google_after",
            {"a_rejected_post_is_corrected_and_sent", club_life_google_after_a_rejected_post_is_corrected_and_sent},
            {"a_post_somebody_deleted_is_sent_again", club_life_google_after_a_post_somebody_deleted_is_sent_again})
