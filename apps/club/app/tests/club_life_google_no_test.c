#include <string.h>

#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { NO_LONG_WAIT_S = 900, NO_FEW_MINUTES_S = 240 };

static void no_open(ctest_t *test) {
    CHECK(test, club_life_twins_open(CLUB_LIFE_TWINS_GOOGLE) && club_life_twins_last_week());
}

static void no_trouble(ctest_t *test) {
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(NO_FEW_MINUTES_S));
    CHECK(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK) <= 1u);
    CHECK(test, club_life_twins_restart() && club_life_pass(NO_FEW_MINUTES_S));
    CHECK(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK) <= 1u);
}

static void no_one_of_each(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
}

static void no_ends_well(ctest_t *test) {
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S / 2));
    no_one_of_each(test);
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live"));
    CHECK(test, club_life_twins_restart() && club_life_pass(CLUB_LIFE_HOUR_S));
    no_one_of_each(test);
    CHECK(test, club_life_twins_calm());
}

static void no_stopped(ctest_t *test, uint16_t status) {
    no_open(test);
    club_life_google.refuse_status = status;
    no_trouble(test);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "action=switch_set"), 1);
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "the channel is stopped"));
}

static void no_repaired_in_time(ctest_t *test, uint16_t status) {
    uint32_t refused;
    no_stopped(test, status);
    refused = club_life_google.refused;
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S / 4));
    CHECK_EQ_U64(test, club_life_google.refused, refused);
    club_life_twins_well();
    CHECK(test, club_life_twins_switch(true));
    no_ends_well(test);
}

static void club_life_google_no_a_refused_token(ctest_t *test) {
    no_repaired_in_time(test, 401);
}

static void club_life_google_no_a_missing_right(ctest_t *test) {
    no_repaired_in_time(test, 403);
}

static void club_life_google_no_a_right_that_comes_back_too_late(ctest_t *test) {
    no_stopped(test, 403);
    CHECK(test, club_life_twins_quiet(3u * CLUB_LIFE_HOUR_S));
    club_life_twins_well();
    CHECK(test, club_life_twins_switch(true) && club_life_pass(NO_FEW_MINUTES_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "action=schedule"), 1);
    CHECK(test, club_life_twins_now(CLUB_LIFE_THIS_WEEK));
    no_ends_well(test);
}

static void no_busy(ctest_t *test, uint32_t wait_s) {
    no_open(test);
    club_life_google.refuse_status = 429;
    club_life_google.retry_after_s = wait_s;
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_SOON_S + 30u));
    CHECK_EQ_U64(test, club_life_google.refused, 1);
    CHECK(test, club_life_twins_calm());
    club_life_twins_well();
    CHECK(test, club_life_twins_restart());
    CHECK(test, club_life_pass(wait_s > 0u ? wait_s - CLUB_LIFE_TWINS_SOON_S : CLUB_LIFE_TWINS_SOON_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    no_ends_well(test);
}

static void club_life_google_no_too_many_calls(ctest_t *test) {
    no_busy(test, 0);
}

static void club_life_google_no_too_many_calls_with_a_waiting_time(ctest_t *test) {
    no_busy(test, NO_LONG_WAIT_S);
}

static void club_life_google_no_a_call_that_never_arrives(ctest_t *test) {
    no_open(test);
    club_life_google.not_reached = 2;
    no_trouble(test);
    no_ends_well(test);
}

CTEST_SUITE("club_life_google_no",
            {"a_refused_token", club_life_google_no_a_refused_token},
            {"a_missing_right", club_life_google_no_a_missing_right},
            {"a_right_that_comes_back_too_late", club_life_google_no_a_right_that_comes_back_too_late},
            {"too_many_calls", club_life_google_no_too_many_calls},
            {"too_many_calls_with_a_waiting_time", club_life_google_no_too_many_calls_with_a_waiting_time},
            {"a_call_that_never_arrives", club_life_google_no_a_call_that_never_arrives})
