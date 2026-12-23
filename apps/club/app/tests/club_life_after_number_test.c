#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_advice.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "ctest/ctest.h"

enum { NUMBER_SETTLE_S = 300, NUMBER_LONG_S = 1200 };

static const char number_by_hand[] = "Written by hand";

static void number_open(ctest_t *test) {
    CHECK(test, club_life_twins_open(CLUB_LIFE_TWINS_TELEGRAM) && club_life_twins_last_week());
}

static void number_write_by_hand(ctest_t *test) {
    club_life_asked *asked = &club_life_telegram.asked[club_life_telegram.sends];
    CHECK_EQ_U64(test, club_life_telegram.sends, 2);
    (void)snprintf(asked->body, sizeof asked->body, "%s", number_by_hand);
    asked->online = true;
    club_life_telegram.sends++;
}

static void number_only_ours_is_deleted(ctest_t *test) {
    CHECK(test, club_life_twins_cancel(CLUB_LIFE_THIS_WEEK) && club_life_pass(NUMBER_LONG_S));
    CHECK_EQ_U64(test, club_life_telegram_online(number_by_hand), 1);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_LAST_WEEK), 1);
}

static void club_life_after_number_a_lost_edit_takes_no_other_number(ctest_t *test) {
    number_open(test);
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(NUMBER_SETTLE_S));
    CHECK(test, club_life_twins_move(CLUB_LIFE_THIS_WEEK));
    club_life_telegram.side = CLUB_LIFE_SIDE_LOST;
    CHECK(test, club_life_twins_edit(CLUB_LIFE_THIS_WEEK, "Corrected Band 02") && club_life_pass(NUMBER_SETTLE_S));
    club_life_twins_well();
    CHECK_EQ_U64(test, club_life_telegram.edits, 1);
    number_write_by_hand(test);
    CHECK(test, club_life_twins_restart());
    CHECK(test, !club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", ",\"message\":\"44\""));
    CHECK(test, club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", ""));
    number_only_ours_is_deleted(test);
    CHECK_EQ_U64(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK), 0);
}

static void club_life_after_number_a_link_of_another_chat_deletes_nothing_here(ctest_t *test) {
    number_open(test);
    club_life_telegram.side = CLUB_LIFE_SIDE_LOST;
    CHECK(test, club_life_twins_plan(CLUB_LIFE_THIS_WEEK) && club_life_pass(NUMBER_SETTLE_S));
    club_life_twins_well();
    number_write_by_hand(test);
    (void)club_life_advice_settle(CLUB_LIFE_THIS_WEEK, "online", ",\"url\":\"https://t.me/another_channel/44\"");
    number_only_ours_is_deleted(test);
    CHECK(test, club_life_twins_online(CLUB_LIFE_THIS_WEEK) == 0u || club_life_advice_names(CLUB_LIFE_THIS_WEEK));
}

CTEST_SUITE("club_life_after_number",
            {"a_lost_edit_takes_no_other_number", club_life_after_number_a_lost_edit_takes_no_other_number},
            {"a_link_of_another_chat_deletes_nothing_here", club_life_after_number_a_link_of_another_chat_deletes_nothing_here})
