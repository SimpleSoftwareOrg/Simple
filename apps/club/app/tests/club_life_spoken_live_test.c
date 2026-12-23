#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_change.h"
#include "apps/club/app/tests/club_life_spoken.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { SPOKEN_TURNS = 4 };

static char spoken_post[CLUB_LIFE_POST_CHARS];

static void spoken_ends(ctest_t *test, bool last_first) {
    CHECK(test, club_life_advice_names(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_spoken_all(CLUB_LIFE_THIS_WEEK, SPOKEN_TURNS, last_first) && club_life_begun_settled(1));
}

static void spoken_live_moved(ctest_t *test, uint8_t channel, bool last_first) {
    CHECK(test, club_life_begun_live(channel) && club_life_twins_move(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_pass(CLUB_LIFE_TWINS_SOON_S));
    spoken_ends(test, last_first);
}

static void spoken_change_refused(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_begun_live(channel) && club_life_twins_rename(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_pass(CLUB_LIFE_TWINS_SOON_S) && club_life_twins_id(CLUB_LIFE_THIS_WEEK, spoken_post));
    club_life_change.next = CLUB_LIFE_CHANGE_REFUSED;
    CHECK(test, club_life_approve(spoken_post) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S));
    spoken_ends(test, false);
}

static void club_life_spoken_live_telegram_live_moved(ctest_t *test) {
    spoken_live_moved(test, CLUB_LIFE_TWINS_TELEGRAM, false);
}

static void club_life_spoken_live_google_live_moved(ctest_t *test) {
    spoken_live_moved(test, CLUB_LIFE_TWINS_GOOGLE, false);
}

static void club_life_spoken_live_facebook_live_moved(ctest_t *test) {
    spoken_live_moved(test, CLUB_LIFE_TWINS_FACEBOOK, false);
}

static void club_life_spoken_live_telegram_change_refused(ctest_t *test) {
    spoken_change_refused(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_spoken_live_google_change_refused(ctest_t *test) {
    spoken_change_refused(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_spoken_live_facebook_change_refused(ctest_t *test) {
    spoken_change_refused(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void spoken_cancelled_by_hand(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_twins_open(channel) && club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S));
    CHECK(test, club_life_twins_cancel(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_SOON_S));
    CHECK(test, club_life_told("\"action\":\"alerts\"", "by hand"));
    CHECK(test, club_life_spoken_all(CLUB_LIFE_THIS_WEEK, SPOKEN_TURNS, true) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S));
    CHECK(test, !club_life_advice_names(CLUB_LIFE_THIS_WEEK));
}

static void club_life_spoken_live_telegram_live_moved_last_alert_first(ctest_t *test) {
    spoken_live_moved(test, CLUB_LIFE_TWINS_TELEGRAM, true);
}

static void club_life_spoken_live_google_live_moved_last_alert_first(ctest_t *test) {
    spoken_live_moved(test, CLUB_LIFE_TWINS_GOOGLE, true);
}

static void club_life_spoken_live_facebook_live_moved_last_alert_first(ctest_t *test) {
    spoken_live_moved(test, CLUB_LIFE_TWINS_FACEBOOK, true);
}

static void club_life_spoken_live_viber_cancelled(ctest_t *test) {
    spoken_cancelled_by_hand(test, CLUB_LIFE_TWINS_VIBER);
}

static void club_life_spoken_live_instagram_cancelled(ctest_t *test) {
    spoken_cancelled_by_hand(test, CLUB_LIFE_TWINS_INSTAGRAM);
}

CTEST_SUITE("club_life_spoken_live",
            {"telegram_live_moved", club_life_spoken_live_telegram_live_moved},
            {"google_live_moved", club_life_spoken_live_google_live_moved},
            {"facebook_live_moved", club_life_spoken_live_facebook_live_moved},
            {"telegram_change_refused", club_life_spoken_live_telegram_change_refused},
            {"google_change_refused", club_life_spoken_live_google_change_refused},
            {"facebook_change_refused", club_life_spoken_live_facebook_change_refused},
            {"telegram_live_moved_last_alert_first", club_life_spoken_live_telegram_live_moved_last_alert_first},
            {"google_live_moved_last_alert_first", club_life_spoken_live_google_live_moved_last_alert_first},
            {"facebook_live_moved_last_alert_first", club_life_spoken_live_facebook_live_moved_last_alert_first},
            {"viber_cancelled", club_life_spoken_live_viber_cancelled},
            {"instagram_cancelled", club_life_spoken_live_instagram_cancelled})
