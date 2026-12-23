#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_life_kit.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "ctest/ctest.h"

enum { BLIND_HAS = CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES | CLUB_LIFE_HAS_GOOGLE, BLIND_CALLS = 14, BLIND_LEAD_S = 120 };

static const char blind_post[] = "a499e880799111b30ed3336c57eb22ac";

static void blind_open(ctest_t *test) {
    CHECK(test, club_life_start(BLIND_HAS));
    for (uint32_t number = 0; number < BLIND_CALLS; number++) {
        CHECK(test, club_life_setup(number));
    }
    CHECK(test, club_life_google_setup());
    CHECK(test, club_life_call("posting", "\"action\":\"rule_set\",\"kind\":\"week_batch_remove\",\"channel\":3"));
}

static void blind_sent(ctest_t *test) {
    blind_open(test);
    club_order_world_picture(1, "night.jpg");
    club_order_world_set(1, 0, "published");
    CHECK(test, club_life_call("sync", "\"action\":\"run\"") && club_life_pass(60));
    CHECK(test, club_life_approve(blind_post) && club_life_schedule(blind_post, BLIND_LEAD_S));
    CHECK(test, club_life_pass(2u * BLIND_LEAD_S));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
}

static void blind_check_rows(ctest_t *test, uint32_t wanted) {
    uint32_t rows = 0;
    CHECK(test, club_life_list_count("alerts", "kind=look_failed", &rows));
    CHECK_EQ_U64(test, rows, wanted);
    CHECK(test, club_life_list_count("alerts", "kind=post_gone", &rows));
    CHECK_EQ_U64(test, rows, 0);
}

static void club_life_google_blind_is_said_after_a_day_and_ends_with_an_answer(ctest_t *test) {
    blind_sent(test);
    club_life_google.not_reached = UINT32_MAX;
    CHECK(test, club_life_pass(CLUB_LIFE_DAY_S / 2));
    blind_check_rows(test, 0);
    CHECK(test, club_life_pass(CLUB_LIFE_DAY_S));
    blind_check_rows(test, 1);
    CHECK(test, club_life_pass(CLUB_LIFE_DAY_S) && club_life_restart(BLIND_HAS));
    blind_check_rows(test, 1);
    club_life_google.not_reached = 0;
    CHECK(test, club_life_pass(CLUB_LIFE_HOUR_S));
    blind_check_rows(test, 0);
}

CTEST_SUITE("club_life_google_blind",
            {"is_said_after_a_day_and_ends_with_an_answer", club_life_google_blind_is_said_after_a_day_and_ends_with_an_answer})
