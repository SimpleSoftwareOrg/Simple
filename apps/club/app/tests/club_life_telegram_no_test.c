#include <string.h>

#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { CHAT_MINUTES_S = 240, CHAT_LONG_WAIT_S = 900 };

static void chat_open(ctest_t *test, club_life_side side) {
    CHECK(test, club_life_twins_open(CLUB_LIFE_TWINS_TELEGRAM) && club_life_twins_last_week());
    club_life_telegram.side = side;
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(CHAT_MINUTES_S));
}

static void chat_ends_well(ctest_t *test) {
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S / 2));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live"));
    CHECK(test, club_life_twins_restart() && club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0"));
}

static void chat_stopped(ctest_t *test, club_life_side side) {
    chat_open(test, side);
    CHECK_EQ_U64(test, club_life_telegram.sends, 2);
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "action=switch_set"), 1);
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "the channel is stopped"));
    CHECK(test, club_life_twins_restart() && club_life_pass(CLUB_LIFE_HOUR_S / 4));
    CHECK_EQ_U64(test, club_life_telegram.sends, 2);
    club_life_twins_well();
    CHECK(test, club_life_twins_switch(true));
    chat_ends_well(test);
}

static void club_life_telegram_no_a_refused_key(ctest_t *test) {
    chat_stopped(test, CLUB_LIFE_SIDE_401);
}

static void club_life_telegram_no_a_missing_right(ctest_t *test) {
    chat_stopped(test, CLUB_LIFE_SIDE_403);
}

static void chat_busy(ctest_t *test, club_life_side side, uint32_t wait_s) {
    chat_open(test, side);
    CHECK_EQ_U64(test, club_life_telegram.sends, 2);
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "alert kind="), 0);
    club_life_twins_well();
    CHECK(test, club_life_twins_restart() && club_life_pass(wait_s - CHAT_MINUTES_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 2);
    chat_ends_well(test);
}

static void club_life_telegram_no_too_many_calls(ctest_t *test) {
    chat_busy(test, CLUB_LIFE_SIDE_429, CHAT_MINUTES_S + 60u);
}

static void club_life_telegram_no_too_many_calls_with_a_waiting_time(ctest_t *test) {
    chat_busy(test, CLUB_LIFE_SIDE_429_WAIT, CHAT_LONG_WAIT_S);
}

static void club_life_telegram_no_a_call_that_never_arrives(ctest_t *test) {
    chat_open(test, CLUB_LIFE_SIDE_LOST_BEFORE);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    club_life_twins_well();
    CHECK(test, club_life_twins_restart());
    chat_ends_well(test);
}

static void chat_unclear(ctest_t *test, club_life_side side) {
    chat_open(test, side);
    club_life_twins_well();
    CHECK(test, club_life_twins_restart() && club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK(test, club_life_twins_quiet(CLUB_LIFE_DAY_S / 2));
    CHECK_EQ_U64(test, club_life_telegram.sends, 2);
    CHECK(test, !club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live"));
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "alert kind=pub_wait"), 1);
}

static void club_life_telegram_no_an_error_with_no_message_is_not_repeated(ctest_t *test) {
    chat_unclear(test, CLUB_LIFE_SIDE_503);
}

static void club_life_telegram_no_an_error_with_a_message_is_not_repeated(ctest_t *test) {
    chat_unclear(test, CLUB_LIFE_SIDE_503_SENT);
}

static void club_life_telegram_no_a_lost_answer_is_not_repeated(ctest_t *test) {
    chat_unclear(test, CLUB_LIFE_SIDE_LOST);
}

static void club_life_telegram_no_a_cut_answer_is_not_repeated(ctest_t *test) {
    chat_unclear(test, CLUB_LIFE_SIDE_CUT);
}

static void club_life_telegram_no_an_unclear_post_cannot_be_sent_round_it(ctest_t *test) {
    chat_open(test, CLUB_LIFE_SIDE_LOST);
    club_life_twins_well();
    CHECK(test, !club_life_twins_edit(CLUB_LIFE_THIS_WEEK, "Again Band 02"));
    CHECK(test, !club_life_twins_now(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_twins_restart() && club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
}

static void club_life_telegram_no_a_message_somebody_deleted(ctest_t *test) {
    chat_open(test, CLUB_LIFE_SIDE_WELL);
    club_life_telegram.asked[1].online = false;
    CHECK(test, club_life_twins_cancel(CLUB_LIFE_THIS_WEEK) && club_life_pass(CLUB_LIFE_HOUR_S));
    CHECK_EQ_U64(test, club_life_telegram.deletes, 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0"));
}

static void club_life_telegram_no_a_channel_that_is_off_stays_silent(ctest_t *test) {
    char post[CLUB_LIFE_POST_CHARS];
    CHECK(test, club_life_twins_both() && club_life_twins_switch(false));
    CHECK(test, club_life_twins_plan(CLUB_LIFE_LAST_WEEK));
    CHECK(test, club_life_compose("beside", CLUB_LIFE_DAY_S, post) && club_life_approve(post));
    CHECK(test, club_life_schedule(post, CLUB_LIFE_TWINS_SOON_S + 30u) && club_life_pass(CLUB_LIFE_HOUR_S / 2));
    CHECK_EQ_U64(test, club_life_telegram.sends, 1);
    CHECK_EQ_U64(test, club_life_google.posts, 0);
}

CTEST_SUITE("club_life_telegram_no",
            {"a_refused_key", club_life_telegram_no_a_refused_key},
            {"a_missing_right", club_life_telegram_no_a_missing_right},
            {"too_many_calls", club_life_telegram_no_too_many_calls},
            {"too_many_calls_with_a_waiting_time", club_life_telegram_no_too_many_calls_with_a_waiting_time},
            {"a_call_that_never_arrives", club_life_telegram_no_a_call_that_never_arrives},
            {"an_error_with_no_message_is_not_repeated", club_life_telegram_no_an_error_with_no_message_is_not_repeated},
            {"an_error_with_a_message_is_not_repeated", club_life_telegram_no_an_error_with_a_message_is_not_repeated},
            {"a_lost_answer_is_not_repeated", club_life_telegram_no_a_lost_answer_is_not_repeated},
            {"a_cut_answer_is_not_repeated", club_life_telegram_no_a_cut_answer_is_not_repeated},
            {"an_unclear_post_cannot_be_sent_round_it", club_life_telegram_no_an_unclear_post_cannot_be_sent_round_it},
            {"a_message_somebody_deleted", club_life_telegram_no_a_message_somebody_deleted},
            {"a_channel_that_is_off_stays_silent", club_life_telegram_no_a_channel_that_is_off_stays_silent})
