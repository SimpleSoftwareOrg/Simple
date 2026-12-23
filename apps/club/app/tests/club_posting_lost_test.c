#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_kit.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/drafting.h"

enum { CLUB_LOST_CHANNEL = 10, CLUB_LOST_EVENT = 1, CLUB_LOST_DUE_S = 7200, CLUB_LOST_SOON_S = 600 };

static const char club_lost_route[] =
    "\"action\":\"route_set\",\"route_id\":11,\"channel\":10,\"brand\":1,\"kind_mask\":1,\"enabled\":true,\"lang\":\"en\"";
static const char club_lost_moved[] = "the event was moved from ";
static const char club_lost_alert[] = "alert kind=approval_lost ";
static char club_lost_post[CLUB_LIFE_POST_CHARS];

static bool club_lost_name_post(void) {
    uint8_t event_id[16];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    club_order_id(event_id, CLUB_LOST_EVENT);
    if (!drafting_post_id(event_id, CLUB_LOST_CHANNEL, "en", post_id)) return false;
    for (uint32_t index = 0; index < EDITORIAL_ID_BYTES; index++) {
        (void)snprintf(club_lost_post + 2u * index, 3, "%02x", (unsigned)post_id[index]);
    }
    return true;
}

static void club_lost_sync(ctest_t *test, uint32_t move, uint32_t pass_s) {
    club_order_world_set(CLUB_LOST_EVENT, move, "published");
    CHECK(test, club_life_call("sync", "\"action\":\"run\""));
    CHECK(test, club_life_pass(pass_s));
}

static void club_lost_plan_an_event(ctest_t *test) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_KEY | CLUB_LIFE_HAS_CALENDAR));
    for (uint32_t number = 0; number < CLUB_LIFE_SETUP_CALLS; number++) {
        CHECK(test, club_life_setup(number));
    }
    CHECK(test, club_life_call("posting", club_lost_route));
    CHECK(test, club_life_switch(true));
    club_lost_sync(test, 0, CLUB_LOST_SOON_S);
    CHECK(test, club_lost_name_post());
    CHECK(test, club_life_approve(club_lost_post));
}

static void club_lost_move_the_event(ctest_t *test) {
    club_lost_sync(test, 1, CLUB_LOST_SOON_S);
}

static bool club_lost_alert_says(const char *words) {
    return club_life_told("\"action\":\"alerts\"", club_lost_alert) && strstr(club_life_reply(), words) != NULL;
}

static bool club_lost_alert_is_gone(void) {
    return club_life_call("posting", "\"action\":\"alerts\"") && strstr(club_life_reply(), club_lost_alert) == NULL;
}

static void club_lost_event_moves_before_the_post_leaves(ctest_t *test) {
    club_lost_plan_an_event(test);
    CHECK(test, club_life_schedule(club_lost_post, CLUB_LOST_DUE_S));
    club_lost_move_the_event(test);
    CHECK(test, club_lost_alert_says(club_lost_moved));
    CHECK(test, club_lost_alert_says("action=approve post_id="));
    CHECK(test, club_life_show(club_lost_post) && strstr(club_life_reply(), "plan lost, it was planned for ") != NULL);
    CHECK(test, club_life_told("\"action\":\"waiting_all\"", "plans_lost count=1 "));
}

static void club_lost_time_passes_and_a_new_plan_ends_it(ctest_t *test) {
    club_lost_event_moves_before_the_post_leaves(test);
    CHECK(test, club_life_pass(CLUB_LOST_DUE_S));
    CHECK(test, club_lost_alert_says(", the time has passed"));
    CHECK_EQ_U64(test, club_life_telegram.sends, 0);
    CHECK(test, club_life_approve(club_lost_post));
    CHECK(test, club_lost_alert_says("action=schedule post_id="));
    CHECK(test, club_life_schedule(club_lost_post, CLUB_LOST_SOON_S));
    CHECK(test, club_lost_alert_is_gone());
    CHECK(test, club_life_pass(2 * CLUB_LOST_SOON_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 1);
}

static void club_lost_approved_without_a_time_has_no_alert(ctest_t *test) {
    club_lost_plan_an_event(test);
    club_lost_move_the_event(test);
    CHECK(test, club_lost_alert_is_gone());
    CHECK(test, club_life_told("\"action\":\"waiting\"", club_lost_post));
}

static void club_lost_withdrawal_ends_it(ctest_t *test) {
    club_lost_event_moves_before_the_post_leaves(test);
    CHECK(test, club_life_withdraw(club_lost_post));
    CHECK(test, club_lost_alert_is_gone());
}

CTEST_SUITE("club_posting_lost",
            {"event_moves_before_the_post_leaves", club_lost_event_moves_before_the_post_leaves},
            {"time_passes_and_a_new_plan_ends_it", club_lost_time_passes_and_a_new_plan_ends_it},
            {"approved_without_a_time_has_no_alert", club_lost_approved_without_a_time_has_no_alert},
            {"withdrawal_ends_it", club_lost_withdrawal_ends_it})
