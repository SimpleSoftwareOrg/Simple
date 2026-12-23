#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_change.h"
#include "apps/club/app/tests/club_life_facebook.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { GONE_BEGUN_DAYS = 5, GONE_BEGUN_EVENING_S = 28200, GONE_BEGUN_LONG_S = 2700, GONE_BEGUN_ARGUMENTS = 128 };

static bool gone_begun_pub(char pub[CLUB_LIFE_POST_CHARS]) {
    static const char before[] = "\\u000apub ";
    memset(pub, 0, CLUB_LIFE_POST_CHARS);
    if (!club_life_twins_show(CLUB_LIFE_THIS_WEEK, before)) return false;
    memcpy(pub, strstr(club_life_reply(), before) + strlen(before), CLUB_LIFE_POST_CHARS - 1u);
    return true;
}

static void gone_begun_online(ctest_t *test) {
    club_life_google.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_facebook.late_looks = CLUB_LIFE_GOOGLE_ALL;
    club_life_change.next = CLUB_LIFE_CHANGE_LOST;
    CHECK(test, club_life_twins_plan_in(CLUB_LIFE_THIS_WEEK, CLUB_LIFE_TWINS_MINUTE_S) && club_life_pass(GONE_BEGUN_LONG_S));
    club_life_twins_well();
    CHECK(test, club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", "") && club_life_pass(CLUB_LIFE_TWINS_SOON_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
}

static void gone_begun_told(ctest_t *test) {
    char pub[CLUB_LIFE_POST_CHARS];
    gone_begun_online(test);
    CHECK(test, gone_begun_pub(pub));
    CHECK(test, club_life_twins_rename(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_SOON_S));
    club_life_twins_by_hand(CLUB_LIFE_THIS_WEEK);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    CHECK(test, club_life_advice_settle_pub(pub, "not_online") && club_life_pass(CLUB_LIFE_TWINS_SOON_S));
}

static void gone_begun_open(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_twins_open(channel) && club_life_twins_last_week());
    gone_begun_told(test);
    CHECK(test, club_life_twins_edit(CLUB_LIFE_THIS_WEEK, "Another Band 02 evening."));
}

static void gone_begun_waits(ctest_t *test, uint8_t channel) {
    gone_begun_open(test, channel);
    for (uint32_t day = 0; day < GONE_BEGUN_DAYS; day++) CHECK(test, club_life_twins_quiet(CLUB_LIFE_DAY_S));
    CHECK(test, club_life_pass(GONE_BEGUN_EVENING_S));
    CHECK(test, club_life_twins_switch(false) && club_life_twins_now(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_pass(GONE_BEGUN_LONG_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    CHECK(test, club_life_twins_switch(true) && club_life_pass(GONE_BEGUN_LONG_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
}

static bool gone_begun_plans_later(void) {
    char post[CLUB_LIFE_POST_CHARS];
    char arguments[GONE_BEGUN_ARGUMENTS];
    if (!club_life_twins_id(CLUB_LIFE_THIS_WEEK, post)) return false;
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"schedule\",\"post_id\":\"%s\",\"due_utc\":%lld", post,
                   (long long)(club_life_wall() + CLUB_LIFE_TWINS_SOON_S));
    return club_life_call("posting", arguments);
}

static void gone_begun_planned_after(ctest_t *test, uint8_t channel) {
    gone_begun_open(test, channel);
    for (uint32_t day = 0; day < GONE_BEGUN_DAYS; day++) CHECK(test, club_life_twins_quiet(CLUB_LIFE_DAY_S));
    CHECK(test, club_life_pass(GONE_BEGUN_EVENING_S + CLUB_LIFE_HOUR_S));
    CHECK(test, !gone_begun_plans_later());
    CHECK(test, strstr(club_life_reply(), "the event has begun, so the post is not sent a second time") != NULL);
    CHECK(test, club_life_pass(GONE_BEGUN_LONG_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
}

static void gone_begun_goes(ctest_t *test, uint8_t channel) {
    gone_begun_open(test, channel);
    CHECK(test, club_life_twins_now(CLUB_LIFE_THIS_WEEK) && club_life_pass(GONE_BEGUN_LONG_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
}

static void club_life_gone_begun_telegram_waits_past_the_start_and_stays_home(ctest_t *test) {
    gone_begun_waits(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_gone_begun_telegram_is_not_planned_after_the_start(ctest_t *test) {
    gone_begun_planned_after(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_gone_begun_telegram_goes_out_before_the_start(ctest_t *test) {
    gone_begun_goes(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_gone_begun_google_waits_past_the_start_and_stays_home(ctest_t *test) {
    gone_begun_waits(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_gone_begun_google_is_not_planned_after_the_start(ctest_t *test) {
    gone_begun_planned_after(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_gone_begun_google_goes_out_before_the_start(ctest_t *test) {
    gone_begun_goes(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_gone_begun_facebook_waits_past_the_start_and_stays_home(ctest_t *test) {
    gone_begun_waits(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_gone_begun_facebook_is_not_planned_after_the_start(ctest_t *test) {
    gone_begun_planned_after(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_gone_begun_facebook_goes_out_before_the_start(ctest_t *test) {
    gone_begun_goes(test, CLUB_LIFE_TWINS_FACEBOOK);
}

CTEST_SUITE("club_life_gone_begun",
            {"telegram_waits_past_the_start_and_stays_home", club_life_gone_begun_telegram_waits_past_the_start_and_stays_home},
            {"telegram_is_not_planned_after_the_start", club_life_gone_begun_telegram_is_not_planned_after_the_start},
            {"telegram_goes_out_before_the_start", club_life_gone_begun_telegram_goes_out_before_the_start},
            {"google_waits_past_the_start_and_stays_home", club_life_gone_begun_google_waits_past_the_start_and_stays_home},
            {"google_is_not_planned_after_the_start", club_life_gone_begun_google_is_not_planned_after_the_start},
            {"google_goes_out_before_the_start", club_life_gone_begun_google_goes_out_before_the_start},
            {"facebook_waits_past_the_start_and_stays_home", club_life_gone_begun_facebook_waits_past_the_start_and_stays_home},
            {"facebook_is_not_planned_after_the_start", club_life_gone_begun_facebook_is_not_planned_after_the_start},
            {"facebook_goes_out_before_the_start", club_life_gone_begun_facebook_goes_out_before_the_start})
