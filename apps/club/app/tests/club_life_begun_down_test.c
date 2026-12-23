#include "apps/club/app/tests/club_life_begun.h"
#include "ctest/ctest.h"

static void begun_down(ctest_t *test, uint8_t channel, int32_t after_start_s) {
    char post[CLUB_LIFE_POST_CHARS];
    CHECK(test, club_life_begun_live(channel) && club_life_begun_go_to(after_start_s));
    CHECK(test, club_life_twins_id(CLUB_LIFE_THIS_WEEK, post) && club_life_withdraw(post) && club_life_begun_reply_is_clean());
    CHECK(test, club_life_begun_settled(0) && club_life_begun_lists_are_clean());
}

static void begun_cancelled(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_begun_live(channel) && club_life_begun_go_to(CLUB_LIFE_BEGUN_AFTER_S));
    CHECK(test, club_life_twins_cancel(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_begun_settled(0) && club_life_begun_lists_are_clean());
}

static void club_life_begun_down_telegram_is_taken_down_after_the_start(ctest_t *test) {
    begun_down(test, CLUB_LIFE_TWINS_TELEGRAM, CLUB_LIFE_BEGUN_AFTER_S);
}

static void club_life_begun_down_google_is_taken_down_after_the_start(ctest_t *test) {
    begun_down(test, CLUB_LIFE_TWINS_GOOGLE, CLUB_LIFE_BEGUN_AFTER_S);
}

static void club_life_begun_down_facebook_is_taken_down_after_the_start(ctest_t *test) {
    begun_down(test, CLUB_LIFE_TWINS_FACEBOOK, CLUB_LIFE_BEGUN_AFTER_S);
}

static void club_life_begun_down_telegram_is_taken_down_after_the_end(ctest_t *test) {
    begun_down(test, CLUB_LIFE_TWINS_TELEGRAM, CLUB_LIFE_BEGUN_OVER_S);
}

static void club_life_begun_down_google_is_taken_down_after_the_end(ctest_t *test) {
    begun_down(test, CLUB_LIFE_TWINS_GOOGLE, CLUB_LIFE_BEGUN_OVER_S);
}

static void club_life_begun_down_facebook_is_taken_down_after_the_end(ctest_t *test) {
    begun_down(test, CLUB_LIFE_TWINS_FACEBOOK, CLUB_LIFE_BEGUN_OVER_S);
}

static void club_life_begun_down_telegram_comes_down_when_cancelled_after_the_start(ctest_t *test) {
    begun_cancelled(test, CLUB_LIFE_TWINS_TELEGRAM);
}

CTEST_SUITE("club_life_begun_down",
            {"telegram_is_taken_down_after_the_start", club_life_begun_down_telegram_is_taken_down_after_the_start},
            {"google_is_taken_down_after_the_start", club_life_begun_down_google_is_taken_down_after_the_start},
            {"facebook_is_taken_down_after_the_start", club_life_begun_down_facebook_is_taken_down_after_the_start},
            {"telegram_is_taken_down_after_the_end", club_life_begun_down_telegram_is_taken_down_after_the_end},
            {"google_is_taken_down_after_the_end", club_life_begun_down_google_is_taken_down_after_the_end},
            {"facebook_is_taken_down_after_the_end", club_life_begun_down_facebook_is_taken_down_after_the_end},
            {"telegram_comes_down_when_cancelled_after_the_start", club_life_begun_down_telegram_comes_down_when_cancelled_after_the_start})
