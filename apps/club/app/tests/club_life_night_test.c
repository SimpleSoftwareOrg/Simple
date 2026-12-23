#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_clock.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { NIGHT_STEPS = 6, NIGHT_TO_HALF_PAST_12_S = 16200, NIGHT_TO_HALF_PAST_11_S = 12600, NIGHT_LAST_MINUTE_S = 71940 };
enum { NIGHT_MORNING_S = 72000, NIGHT_LEAD_S = 2400 };

static char night_post[CLUB_LIFE_POST_CHARS];

static bool night_open(uint8_t channel) {
    return club_life_begun_unsent(channel) && club_life_twins_id(CLUB_LIFE_THIS_WEEK, night_post);
}

static bool night_half_past_midnight(uint8_t channel) {
    return club_life_clock_google_has(channel, "\"day\":28},\"startTime\":{\"hours\":0,\"minutes\":30");
}

static bool night_open_from(uint8_t channel, uint32_t seconds) {
    return night_open(channel) && club_life_twins_move_by(CLUB_LIFE_THIS_WEEK, seconds);
}

static bool night_opened_at(uint8_t channel, int32_t seconds) {
    return night_open(channel) && club_life_begun_go_to(seconds);
}

static void night_held(ctest_t *test, uint8_t channel) {
    CHECK(test, night_opened_at(channel, -(CLUB_LIFE_DAY_S * 2 + NIGHT_MORNING_S)));
    CHECK(test, club_life_approve(night_post) && club_life_clock_plan_at(night_post, "2027-01-25 23:59"));
    CHECK(test, club_life_clock_says("Monday, 25 January 2027 at 23:59"));
    CHECK(test, club_life_twins_switch(false) && club_life_begun_go_to(-(CLUB_LIFE_DAY_S + NIGHT_LAST_MINUTE_S - NIGHT_LEAD_S)));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    CHECK(test, club_life_twins_switch(true) && club_life_begun_settled(1));
}

static void night_after_midnight(ctest_t *test, uint8_t channel) {
    CHECK(test, night_open_from(channel, NIGHT_TO_HALF_PAST_12_S));
    CHECK(test, club_life_begun_go_to(-CLUB_LIFE_HOUR_S) && club_life_approve(night_post) && club_life_clock_plan_at(night_post, "2027-01-27 23:50"));
    CHECK(test, club_life_clock_says("Wednesday, 27 January 2027 at 23:50"));
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "starts: Thursday, 28 January 2027 at 00:30") && club_life_begun_settled(1));
    CHECK(test, night_half_past_midnight(channel));
}

static void night_moved_over(ctest_t *test, uint8_t channel) {
    CHECK(test, night_open_from(channel, NIGHT_TO_HALF_PAST_11_S));
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S));
    CHECK(test, club_life_twins_move(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_SOON_S));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "its start, from 2027-01-27 23:30 to 2027-01-28 00:30"));
    CHECK(test, club_life_advice_follow_all(NIGHT_STEPS, false) && club_life_begun_settled(1));
    CHECK(test, night_half_past_midnight(channel));
}

static void club_life_night_telegram_held_over_midnight(ctest_t *test) {
    night_held(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_night_google_held_over_midnight(ctest_t *test) {
    night_held(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_night_telegram_event_after_midnight(ctest_t *test) {
    night_after_midnight(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_night_google_event_after_midnight(ctest_t *test) {
    night_after_midnight(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_night_facebook_event_after_midnight(ctest_t *test) {
    night_after_midnight(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_night_telegram_moved_over_midnight(ctest_t *test) {
    night_moved_over(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_night_google_moved_over_midnight(ctest_t *test) {
    night_moved_over(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_night_facebook_moved_over_midnight(ctest_t *test) {
    night_moved_over(test, CLUB_LIFE_TWINS_FACEBOOK);
}

CTEST_SUITE("club_life_night",
            {"telegram_held_over_midnight", club_life_night_telegram_held_over_midnight},
            {"google_held_over_midnight", club_life_night_google_held_over_midnight},
            {"telegram_event_after_midnight", club_life_night_telegram_event_after_midnight},
            {"google_event_after_midnight", club_life_night_google_event_after_midnight},
            {"facebook_event_after_midnight", club_life_night_facebook_event_after_midnight},
            {"telegram_moved_over_midnight", club_life_night_telegram_moved_over_midnight},
            {"google_moved_over_midnight", club_life_night_google_moved_over_midnight},
            {"facebook_moved_over_midnight", club_life_night_facebook_moved_over_midnight})
