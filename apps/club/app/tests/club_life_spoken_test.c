#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_hands.h"
#include "apps/club/app/tests/club_life_spoken.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { SPOKEN_TURNS = 4, SPOKEN_LATE_S = 25200, SPOKEN_LEAD_S = 7200, SPOKEN_SAID = 640 };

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

static bool spoken_take_place_away(void) {
    return club_life_call("posting", "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":10,\"destinations\":[]");
}

static void spoken_leaves_at_its_time(ctest_t *test) {
    CHECK(test, club_life_pass(SPOKEN_LEAD_S) && club_life_begun_settled(1));
}

static void club_life_spoken_telegram_nowhere(ctest_t *test) {
    CHECK(test, spoken_open(CLUB_LIFE_TWINS_TELEGRAM) && spoken_take_place_away());
    CHECK(test, club_life_approve(spoken_post) && strstr(club_life_reply(), "This post goes nowhere yet and is not sent: ") != NULL);
    CHECK(test, club_life_schedule(spoken_post, SPOKEN_LEAD_S));
    CHECK(test, club_life_told("\"action\":\"waiting\"", " action=route_ids_set route_id=0 channel=10 "));
    CHECK(test, club_life_spoken_alert(CLUB_LIFE_THIS_WEEK) && club_life_begun_settled(0));
    spoken_leaves_at_its_time(test);
}

static void club_life_spoken_telegram_nowhere_approve(ctest_t *test) {
    static char sentence[SPOKEN_SAID];
    CHECK(test, spoken_open(CLUB_LIFE_TWINS_TELEGRAM) && spoken_take_place_away());
    CHECK(test, club_life_approve(spoken_post));
    (void)snprintf(sentence, sizeof sentence, "%s", club_life_reply());
    CHECK(test, club_life_spoken_do(CLUB_LIFE_THIS_WEEK, sentence));
    CHECK(test, club_life_schedule(spoken_post, SPOKEN_LEAD_S));
    spoken_leaves_at_its_time(test);
}

static bool spoken_withdrawn_while_off(uint8_t channel) {
    if (!spoken_open(channel) || !club_life_twins_plan(CLUB_LIFE_THIS_WEEK) || !club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S)) return false;
    return club_life_twins_switch(false) && club_life_withdraw(spoken_post);
}

static void spoken_off_ends(ctest_t *test) {
    CHECK(test, club_life_begun_settled(0) && club_life_twins_switch(true));
    CHECK(test, club_life_pass(CLUB_LIFE_TWINS_SOON_S) && club_life_begun_settled(0));
}

static void spoken_off(ctest_t *test, uint8_t channel) {
    CHECK(test, spoken_withdrawn_while_off(channel) && strstr(club_life_reply(), "does not delete it now: the channel is switched off") != NULL);
    CHECK(test, club_life_spoken_alert(CLUB_LIFE_THIS_WEEK));
    spoken_off_ends(test);
}

static void club_life_spoken_telegram_off(ctest_t *test) {
    spoken_off(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_spoken_google_off(ctest_t *test) {
    spoken_off(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_spoken_facebook_off(ctest_t *test) {
    spoken_off(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_spoken_telegram_off_withdraw(ctest_t *test) {
    static char sentence[SPOKEN_SAID];
    const char *told;
    CHECK(test, spoken_withdrawn_while_off(CLUB_LIFE_TWINS_TELEGRAM));
    told = strstr(club_life_reply(), "The message is still on the channel");
    CHECK(test, told != NULL);
    (void)snprintf(sentence, sizeof sentence, "%s", told == NULL ? "" : told);
    CHECK(test, club_life_spoken_do(CLUB_LIFE_THIS_WEEK, sentence));
    spoken_off_ends(test);
}

CTEST_SUITE("club_life_spoken",
            {"telegram_off", club_life_spoken_telegram_off},
            {"google_off", club_life_spoken_google_off},
            {"facebook_off", club_life_spoken_facebook_off},
            {"telegram_off_withdraw", club_life_spoken_telegram_off_withdraw},
            {"telegram_nowhere", club_life_spoken_telegram_nowhere},
            {"telegram_nowhere_approve", club_life_spoken_telegram_nowhere_approve},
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
