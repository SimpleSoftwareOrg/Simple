#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_begun.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { QUEUED_STEPS = 6 };

static const char queued_text[] = "Person wrote Band 02";
static char queued_post[CLUB_LIFE_POST_CHARS];

static bool queued_approve(void) {
    return club_life_pass(CLUB_LIFE_TWINS_SOON_S) && club_life_approve(queued_post) && club_life_pass(CLUB_LIFE_TWINS_SOON_S);
}

static void queued_change(ctest_t *test, uint8_t channel) {
    CHECK(test, club_life_begun_live(channel) && club_life_twins_id(CLUB_LIFE_THIS_WEEK, queued_post));
    CHECK(test, club_life_twins_switch(false) && club_life_twins_rename(CLUB_LIFE_THIS_WEEK) && queued_approve());
    CHECK_EQ_U64(test, club_life_begun_edits(), 0);
}

static void queued_runs(ctest_t *test, bool restarts) {
    if (restarts) CHECK(test, club_life_twins_restart());
    CHECK(test, club_life_twins_switch(true) && club_life_pass(CLUB_LIFE_BEGUN_SETTLE_S));
}

static void queued_withdrawn(ctest_t *test, uint8_t channel, bool restarts) {
    queued_change(test, channel);
    CHECK(test, club_life_withdraw(queued_post) && club_life_pass(CLUB_LIFE_TWINS_SOON_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    queued_runs(test, restarts);
    CHECK(test, club_life_begun_settled(0) && club_life_begun_edits() == 0u);
}

static void queued_newer_text(ctest_t *test, uint8_t channel) {
    queued_change(test, channel);
    CHECK(test, club_life_twins_move(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_SOON_S));
    CHECK(test, club_life_twins_edit(CLUB_LIFE_THIS_WEEK, queued_text) && club_life_begun_edits() == 0u);
    queued_runs(test, false);
    CHECK(test, club_life_begun_settled(1) && club_life_twins_text(queued_text) == 1u);
    CHECK_EQ_U64(test, club_life_begun_edits(), 1);
}

static void queued_event_moves(ctest_t *test, uint8_t channel, bool restarts) {
    queued_change(test, channel);
    CHECK(test, club_life_twins_move(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_TWINS_SOON_S));
    queued_runs(test, restarts);
    CHECK_EQ_U64(test, club_life_begun_edits(), 0);
    CHECK(test, club_life_advice_names(CLUB_LIFE_THIS_WEEK) && !club_life_told("\"action\":\"alerts\"", "the channel refused"));
    CHECK(test, club_life_advice_follow_all(QUEUED_STEPS, false));
    CHECK(test, club_life_begun_settled(1) && !club_life_twins_has_old_title(CLUB_LIFE_THIS_WEEK));
    CHECK_EQ_U64(test, club_life_begun_edits(), 1);
}

static void club_life_queued_telegram_withdrawn_while_it_waits(ctest_t *test) {
    queued_withdrawn(test, CLUB_LIFE_TWINS_TELEGRAM, false);
}

static void club_life_queued_google_withdrawn_while_it_waits(ctest_t *test) {
    queued_withdrawn(test, CLUB_LIFE_TWINS_GOOGLE, false);
}

static void club_life_queued_facebook_withdrawn_while_it_waits(ctest_t *test) {
    queued_withdrawn(test, CLUB_LIFE_TWINS_FACEBOOK, false);
}

static void club_life_queued_telegram_only_the_newest_text_leaves(ctest_t *test) {
    queued_newer_text(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_queued_google_only_the_newest_text_leaves(ctest_t *test) {
    queued_newer_text(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_queued_telegram_moved_while_it_waits(ctest_t *test) {
    queued_event_moves(test, CLUB_LIFE_TWINS_TELEGRAM, false);
}

static void club_life_queued_google_moved_while_it_waits(ctest_t *test) {
    queued_event_moves(test, CLUB_LIFE_TWINS_GOOGLE, false);
}

static void club_life_queued_facebook_moved_while_it_waits(ctest_t *test) {
    queued_event_moves(test, CLUB_LIFE_TWINS_FACEBOOK, false);
}

static void club_life_queued_telegram_withdrawn_while_it_waits_after_a_restart(ctest_t *test) {
    queued_withdrawn(test, CLUB_LIFE_TWINS_TELEGRAM, true);
}

static void club_life_queued_telegram_moved_while_it_waits_after_a_restart(ctest_t *test) {
    queued_event_moves(test, CLUB_LIFE_TWINS_TELEGRAM, true);
}

CTEST_SUITE("club_life_queued",
            {"telegram_withdrawn_while_it_waits", club_life_queued_telegram_withdrawn_while_it_waits},
            {"google_withdrawn_while_it_waits", club_life_queued_google_withdrawn_while_it_waits},
            {"facebook_withdrawn_while_it_waits", club_life_queued_facebook_withdrawn_while_it_waits},
            {"telegram_only_the_newest_text_leaves", club_life_queued_telegram_only_the_newest_text_leaves},
            {"google_only_the_newest_text_leaves", club_life_queued_google_only_the_newest_text_leaves},
            {"telegram_moved_while_it_waits", club_life_queued_telegram_moved_while_it_waits},
            {"google_moved_while_it_waits", club_life_queued_google_moved_while_it_waits},
            {"facebook_moved_while_it_waits", club_life_queued_facebook_moved_while_it_waits},
            {"telegram_withdrawn_while_it_waits_after_a_restart", club_life_queued_telegram_withdrawn_while_it_waits_after_a_restart},
            {"telegram_moved_while_it_waits_after_a_restart", club_life_queued_telegram_moved_while_it_waits_after_a_restart})
