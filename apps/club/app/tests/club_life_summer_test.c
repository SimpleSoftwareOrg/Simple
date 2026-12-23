#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_clock.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { SUMMER_ARGUMENTS = 128, SUMMER_STEPS = 6, SUMMER_WEEK_S = 604800, SUMMER_MONDAY_9_UTC = 1801461600 };
enum { SUMMER_MONDAY_LEAD_S = 216600, SUMMER_CHANGE_LEAD_S = 322800, SUMMER_DATES = 2, SUMMER_DUE = 11 };

static const char summer_spring[] = "\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,"
                                   "\"dst_start_month\":1,\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1";
static const char summer_autumn[] = "\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":7200,\"dst_offset_s\":10800,"
                                   "\"dst_start_month\":7,\"dst_start_hour_utc\":1,\"dst_end_month\":1,\"dst_end_hour_utc\":1";
static char summer_post[CLUB_LIFE_POST_CHARS];

static bool summer_open(uint8_t channel) {
    return club_life_begun_unsent(channel) && club_life_twins_id(CLUB_LIFE_THIS_WEEK, summer_post);
}

static bool summer_february(uint8_t channel, const char *zone) {
    if (!summer_open(channel) || !club_life_call("posting", zone)) return false;
    return club_life_twins_move_by(CLUB_LIFE_THIS_WEEK, SUMMER_WEEK_S) && club_life_approve(summer_post);
}

static void summer_planned_over_the_change(ctest_t *test, uint8_t channel) {
    CHECK(test, summer_february(channel, summer_spring) && club_life_clock_plan_at(summer_post, "2027-02-01 09:00"));
    CHECK(test, club_life_clock_says("Monday, 1 February 2027 at 09:00 venue time (due_utc 1801461600)"));
    CHECK(test, club_life_begun_go_to(-SUMMER_MONDAY_LEAD_S) && club_life_begun_settled(1));
    CHECK(test, club_life_clock_left_utc(channel) >= SUMMER_MONDAY_9_UTC && club_life_clock_left_utc(channel) < SUMMER_MONDAY_9_UTC + CLUB_LIFE_TWINS_MINUTE_S);
}

static bool summer_choices(char due[SUMMER_DATES][SUMMER_DUE]) {
    static const char before[] = "due_utc ";
    const char *place = club_life_reply();
    for (uint32_t index = 0; index < SUMMER_DATES; index++) {
        place = strstr(place, before);
        if (place == NULL) return false;
        place += strlen(before);
        (void)snprintf(due[index], SUMMER_DUE, "%.10s", place);
    }
    return strcmp(due[0], due[1]) != 0;
}

static bool summer_choose(const char *due) {
    char arguments[SUMMER_ARGUMENTS];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"schedule\",\"post_id\":\"%s\",\"due_utc\":%s", summer_post, due);
    return club_life_call("posting", arguments);
}

static void summer_no_such_hour(ctest_t *test, const char *zone) {
    char due[SUMMER_DATES][SUMMER_DUE];
    CHECK(test, summer_february(CLUB_LIFE_TWINS_TELEGRAM, zone) && !club_life_clock_plan_at(summer_post, "2027-01-31 03:30"));
    CHECK(test, summer_choices(due));
    CHECK(test, summer_choose(due[0]) && summer_choose(due[1]));
    CHECK(test, club_life_begun_go_to(-SUMMER_CHANGE_LEAD_S) && club_life_pass(CLUB_LIFE_HOUR_S * 2) && club_life_begun_settled(1));
}

static void club_life_summer_hour_that_does_not_exist(ctest_t *test) {
    summer_no_such_hour(test, summer_spring);
}

static void club_life_summer_hour_that_comes_twice(ctest_t *test) {
    summer_no_such_hour(test, summer_autumn);
}

static void club_life_summer_google_moved_over_the_change(ctest_t *test) {
    CHECK(test, club_life_begun_live(CLUB_LIFE_TWINS_GOOGLE) && club_life_call("posting", summer_spring));
    CHECK(test, club_life_twins_move_by(CLUB_LIFE_THIS_WEEK, SUMMER_WEEK_S) && club_life_pass(CLUB_LIFE_TWINS_SOON_S));
    CHECK(test, club_life_advice_follow_all(SUMMER_STEPS, false) && club_life_begun_settled(1));
    CHECK(test, club_life_clock_google_has(CLUB_LIFE_TWINS_GOOGLE, "\"day\":3},\"startTime\":{\"hours\":21,\"minutes\":0"));
}

static void club_life_summer_telegram_planned_over_the_clock_change(ctest_t *test) {
    summer_planned_over_the_change(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_summer_google_planned_over_the_clock_change(ctest_t *test) {
    summer_planned_over_the_change(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_summer_facebook_planned_over_the_clock_change(ctest_t *test) {
    summer_planned_over_the_change(test, CLUB_LIFE_TWINS_FACEBOOK);
}

CTEST_SUITE("club_life_summer",
            {"hour_that_does_not_exist", club_life_summer_hour_that_does_not_exist},
            {"hour_that_comes_twice", club_life_summer_hour_that_comes_twice},
            {"google_moved_over_the_change", club_life_summer_google_moved_over_the_change},
            {"telegram_planned_over_the_clock_change", club_life_summer_telegram_planned_over_the_clock_change},
            {"google_planned_over_the_clock_change", club_life_summer_google_planned_over_the_clock_change},
            {"facebook_planned_over_the_clock_change", club_life_summer_facebook_planned_over_the_clock_change})
