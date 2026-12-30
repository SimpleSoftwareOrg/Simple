#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { UNREAD_SETTLE_S = 300, UNREAD_LONG_S = 2700, UNREAD_STEPS = 5 };

static const char unread_new_text[] = "Person wrote Band 02";

static bool unread_says(const char *words) {
    return strstr(club_life_reply(), words) != NULL;
}

static void unread_open(ctest_t *test, club_life_side side) {
    CHECK(test, club_life_twins_open(CLUB_LIFE_TWINS_TELEGRAM) && club_life_twins_last_week());
    club_life_telegram.side = side;
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(UNREAD_SETTLE_S));
    club_life_twins_well();
    CHECK_EQ_U64(test, club_life_telegram.sends, 2);
}

static void unread_is_online_once(ctest_t *test, uint32_t sends) {
    CHECK(test, club_life_twins_restart() && club_life_pass(UNREAD_LONG_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, sends);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
}

static void unread_lists_say_look(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "the channel gave no clear answer; the post may be online"), 1);
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "action=resolve pub_id="), 1);
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "alert kind="), 1);
    CHECK_EQ_U64(test, club_life_twins_rows("waiting", "state=waits_person action=resolve"), 1);
    CHECK_EQ_U64(test, club_life_twins_rows("waiting", "state="), 1);
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=waits_person action=resolve"));
}

static void unread_finds_no_way_round(ctest_t *test) {
    char post[CLUB_LIFE_POST_CHARS];
    CHECK(test, !club_life_twins_edit(CLUB_LIFE_THIS_WEEK, unread_new_text) && unread_says("call resolve with pub_id="));
    CHECK(test, !club_life_twins_now(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_twins_id(CLUB_LIFE_THIS_WEEK, post));
    (void)club_life_approve(post);
    CHECK(test, !club_life_twins_now(CLUB_LIFE_THIS_WEEK));
}

static void club_life_unread_a_person_is_asked_and_nothing_goes_out_twice(ctest_t *test) {
    unread_open(test, CLUB_LIFE_SIDE_TOO_LARGE);
    unread_lists_say_look(test);
    unread_finds_no_way_round(test);
    unread_is_online_once(test, 2);
    unread_lists_say_look(test);
    CHECK(test, club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", ",\"message\":\"43\""));
    CHECK(test, club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live"));
    unread_is_online_once(test, 2);
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0"));
}

static void unread_steps(ctest_t *test, bool last_first) {
    unread_open(test, CLUB_LIFE_SIDE_TOO_LARGE);
    club_life_advice_wants(true);
    CHECK(test, club_life_advice_follow_all(UNREAD_STEPS, last_first));
    unread_is_online_once(test, 2);
    CHECK(test, club_life_told("\"action\":\"alerts\"", "alerts: 0"));
}

static void club_life_unread_the_steps_of_the_lists_send_nothing(ctest_t *test) {
    unread_steps(test, false);
    unread_steps(test, true);
}

static void club_life_unread_the_steps_of_a_refusal_send_nothing(ctest_t *test) {
    unread_open(test, CLUB_LIFE_SIDE_TOO_LARGE);
    CHECK(test, !club_life_twins_again(CLUB_LIFE_THIS_WEEK, unread_new_text));
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "action=resolve pub_id="), 1);
    unread_is_online_once(test, 2);
    CHECK_EQ_U64(test, club_life_twins_text(unread_new_text), 0);
}

static void club_life_unread_a_post_that_is_not_there_goes_out_once_more(ctest_t *test) {
    unread_open(test, CLUB_LIFE_SIDE_TOO_LARGE);
    club_life_twins_by_hand(CLUB_LIFE_THIS_WEEK);
    CHECK(test, club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "send_again", ""));
    CHECK(test, club_life_pass(UNREAD_SETTLE_S) && club_life_twins_show(CLUB_LIFE_THIS_WEEK, "state=live"));
    unread_is_online_once(test, 3);
}

static void club_life_unread_a_change_is_asked_only_once(ctest_t *test) {
    unread_open(test, CLUB_LIFE_SIDE_WELL);
    club_life_telegram.side = CLUB_LIFE_SIDE_TOO_LARGE;
    CHECK(test, club_life_twins_edit(CLUB_LIFE_THIS_WEEK, unread_new_text) && club_life_pass(UNREAD_LONG_S));
    club_life_twins_well();
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "action=resolve pub_id="), 1);
    CHECK_EQ_U64(test, club_life_twins_text(unread_new_text), 1);
    unread_is_online_once(test, 2);
    CHECK_EQ_U64(test, club_life_telegram.edits, 1);
}

static void club_life_unread_a_text_refused_for_its_size_stays_refused(ctest_t *test) {
    unread_open(test, CLUB_LIFE_SIDE_413);
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "alert kind=post_failed"), 1);
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "reason=Request Entity Too Large"), 1);
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "may be online"), 0);
    CHECK_EQ_U64(test, club_life_twins_rows("waiting", "state=failed"), 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
    CHECK(test, club_life_twins_again(CLUB_LIFE_THIS_WEEK, unread_new_text) && club_life_pass(UNREAD_SETTLE_S));
    unread_is_online_once(test, 3);
}

CTEST_SUITE("club_life_unread",
            {"a_person_is_asked_and_nothing_goes_out_twice", club_life_unread_a_person_is_asked_and_nothing_goes_out_twice},
            {"the_steps_of_the_lists_send_nothing", club_life_unread_the_steps_of_the_lists_send_nothing},
            {"the_steps_of_a_refusal_send_nothing", club_life_unread_the_steps_of_a_refusal_send_nothing},
            {"a_post_that_is_not_there_goes_out_once_more", club_life_unread_a_post_that_is_not_there_goes_out_once_more},
            {"a_change_is_asked_only_once", club_life_unread_a_change_is_asked_only_once},
            {"a_text_refused_for_its_size_stays_refused", club_life_unread_a_text_refused_for_its_size_stays_refused})
