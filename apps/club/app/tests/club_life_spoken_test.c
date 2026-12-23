#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_hands.h"
#include "apps/club/app/tests/club_life_spoken.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { SPOKEN_TURNS = 4, SPOKEN_LATE_S = 25200, SPOKEN_LEAD_S = 7200 };

static char spoken_post[CLUB_LIFE_POST_CHARS];

static bool spoken_open(uint8_t channel) {
    return club_life_begun_unsent(channel) && club_life_twins_id(CLUB_LIFE_THIS_WEEK, spoken_post);
}

static void spoken_ends(ctest_t *test, uint32_t online) {
    CHECK(test, club_life_advice_names(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_spoken_all(CLUB_LIFE_THIS_WEEK, SPOKEN_TURNS, false) && club_life_begun_settled(online));
}

static void spoken_draft(ctest_t *test, uint8_t channel) {
    CHECK(test, spoken_open(channel));
    CHECK(test, club_life_spoken_alert(CLUB_LIFE_THIS_WEEK) && club_life_twins_now(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_begun_settled(1));
}

static void spoken_plan_lost(ctest_t *test, uint8_t channel) {
    CHECK(test, spoken_open(channel) && club_life_twins_plan_in(CLUB_LIFE_THIS_WEEK, SPOKEN_LEAD_S));
    CHECK(test, club_life_twins_move(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_SOON_S));
    spoken_ends(test, 1);
}

static bool spoken_off_too_long(uint8_t channel) {
    if (!spoken_open(channel) || !club_life_twins_plan(CLUB_LIFE_THIS_WEEK) || !club_life_twins_switch(false)) return false;
    return club_life_pass(SPOKEN_LATE_S) && club_life_twins_switch(true) && club_life_pass(CLUB_LIFE_TWINS_SOON_S);
}

static void spoken_missed(ctest_t *test, uint8_t channel) {
    CHECK(test, spoken_off_too_long(channel) && club_life_told("\"action\":\"alerts\"", "do=look at waiting, 1 can still be scheduled again"));
    CHECK(test, club_life_spoken_waiting(CLUB_LIFE_THIS_WEEK) && club_life_begun_settled(1));
}

static void spoken_refused(ctest_t *test, uint8_t channel) {
    CHECK(test, spoken_open(channel) && club_life_twins_picture(CLUB_LIFE_THIS_WEEK, "blue"));
    club_life_hands.refuse_pictures = true;
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S));
    club_life_hands.refuse_pictures = false;
    spoken_ends(test, 1);
}

static void club_life_spoken_telegram_draft(ctest_t *test) {
    spoken_draft(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_spoken_google_draft(ctest_t *test) {
    spoken_draft(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_spoken_facebook_draft(ctest_t *test) {
    spoken_draft(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_spoken_telegram_plan_lost(ctest_t *test) {
    spoken_plan_lost(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_spoken_google_plan_lost(ctest_t *test) {
    spoken_plan_lost(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_spoken_facebook_plan_lost(ctest_t *test) {
    spoken_plan_lost(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_spoken_telegram_missed(ctest_t *test) {
    spoken_missed(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_spoken_google_missed(ctest_t *test) {
    spoken_missed(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_spoken_facebook_missed(ctest_t *test) {
    spoken_missed(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_spoken_telegram_refused(ctest_t *test) {
    spoken_refused(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_spoken_google_refused(ctest_t *test) {
    spoken_refused(test, CLUB_LIFE_TWINS_GOOGLE);
}

CTEST_SUITE("club_life_spoken",
            {"telegram_draft", club_life_spoken_telegram_draft},
            {"google_draft", club_life_spoken_google_draft},
            {"facebook_draft", club_life_spoken_facebook_draft},
            {"telegram_plan_lost", club_life_spoken_telegram_plan_lost},
            {"google_plan_lost", club_life_spoken_google_plan_lost},
            {"facebook_plan_lost", club_life_spoken_facebook_plan_lost},
            {"telegram_missed", club_life_spoken_telegram_missed},
            {"google_missed", club_life_spoken_google_missed},
            {"facebook_missed", club_life_spoken_facebook_missed},
            {"telegram_refused", club_life_spoken_telegram_refused},
            {"google_refused", club_life_spoken_google_refused})
