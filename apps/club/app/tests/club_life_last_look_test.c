#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_hands.h"
#include "apps/club/app/tests/club_life_twins.h"
#include "apps/club/app/tests/club_life_window.h"
#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"

enum { LOOK_AFTER_S = 900, LOOK_ARGS = 160, LOOK_ZONE_S = 7200, LOOK_AWAY_S = 7200 };

static char look_post[CLUB_LIFE_POST_CHARS];

static uint32_t look_online(uint8_t channel) {
    if (channel == CLUB_LIFE_TWINS_INSTAGRAM || channel == CLUB_LIFE_TWINS_VIBER) return club_life_hands.posts;
    return club_life_twins_online(CLUB_LIFE_THIS_WEEK);
}

static void look_reach(ctest_t *test, uint8_t channel) {
    const uint16_t operation = channel == CLUB_LIFE_TWINS_INSTAGRAM ? CHANNELS_OP_PUBLISH_STEP : CHANNELS_OP_SEND;
    club_life_hands.posts = 0;
    CHECK(test, club_life_twins_open(channel) && club_life_twins_plan(CLUB_LIFE_THIS_WEEK));
    CHECK(test, club_life_twins_id(CLUB_LIFE_THIS_WEEK, look_post) && club_life_window_reach(operation));
    CHECK_EQ_U64(test, look_online(channel), 0);
}

static void look_restarts(ctest_t *test, uint32_t restarts) {
    for (uint32_t turn = 0; turn < restarts; turn++) CHECK(test, club_sim_stopped() && club_sim_again());
}

static void look_nothing_is_asked(ctest_t *test) {
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", look_post), 0);
    CHECK_EQ_U64(test, club_life_twins_rows("waiting", look_post), 0);
}

static void look_off(ctest_t *test, uint8_t channel) {
    for (uint32_t restarts = 0; restarts < 2u; restarts++) {
        look_reach(test, channel);
        CHECK(test, club_life_twins_switch(false));
        look_restarts(test, restarts);
        CHECK(test, club_life_pass(LOOK_AFTER_S));
        CHECK_EQ_U64(test, look_online(channel), 0);
        CHECK_EQ_U64(test, club_life_twins_rows("waiting", "the channel is switched off"), 1);
        CHECK(test, club_life_twins_switch(true) && club_life_pass(LOOK_AFTER_S));
        CHECK_EQ_U64(test, look_online(channel), 1);
        look_nothing_is_asked(test);
    }
}

static void look_plan_again(ctest_t *test) {
    CHECK(test, club_life_twins_again(CLUB_LIFE_THIS_WEEK, "Band 02 comes again"));
    CHECK(test, club_life_pass(LOOK_AFTER_S));
    CHECK_EQ_U64(test, look_online(CLUB_LIFE_TWINS_TELEGRAM), 1);
    CHECK_EQ_U64(test, club_life_telegram.sends, 1);
    look_nothing_is_asked(test);
}

static bool look_quiet(const char *kind) {
    char arguments[LOOK_ARGS];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"rule_set\",\"kind\":\"%s\",\"local_day\":%lld", kind,
                   (long long)((club_life_wall() + LOOK_ZONE_S) / CLUB_LIFE_DAY_S));
    return club_life_call("posting", arguments);
}

static void club_life_look_a_day_made_quiet(ctest_t *test) {
    for (uint32_t restarts = 0; restarts < 3u; restarts++) {
        look_reach(test, CLUB_LIFE_TWINS_TELEGRAM);
        CHECK(test, look_quiet("quiet_date_add") && strstr(club_life_reply(), "have not left") != NULL);
        look_restarts(test, restarts);
        CHECK(test, club_life_pass(LOOK_AFTER_S));
        CHECK_EQ_U64(test, club_life_telegram.sends, 0);
        CHECK_EQ_U64(test, club_life_twins_rows("alerts", "its day was made a quiet day"), 1);
        CHECK_EQ_U64(test, club_life_twins_rows("waiting", "state=failed"), 1);
        CHECK(test, look_quiet("quiet_date_remove") && club_life_pass(LOOK_AFTER_S));
        CHECK_EQ_U64(test, club_life_telegram.sends, 0);
        look_plan_again(test);
    }
}

static void club_life_look_later_than_the_limit(ctest_t *test) {
    look_reach(test, CLUB_LIFE_TWINS_TELEGRAM);
    CHECK(test, club_sim_stopped());
    hostsim_advance(&club_sim_host, (uint64_t)LOOK_AWAY_S * 1000u);
    CHECK(test, club_sim_again() && club_life_pass(LOOK_AFTER_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 0);
    CHECK_EQ_U64(test, club_life_twins_rows("alerts", "kind=post_missed"), 1);
    CHECK_EQ_U64(test, club_life_twins_rows("waiting", "state=missed"), 1);
    CHECK(test, club_life_twins_now(CLUB_LIFE_THIS_WEEK) && club_life_pass(LOOK_AFTER_S));
    CHECK_EQ_U64(test, club_life_telegram.sends, 1);
    look_nothing_is_asked(test);
}

static void club_life_look_off_on_telegram(ctest_t *test) {
    look_off(test, CLUB_LIFE_TWINS_TELEGRAM);
}

static void club_life_look_off_on_google(ctest_t *test) {
    look_off(test, CLUB_LIFE_TWINS_GOOGLE);
}

static void club_life_look_off_on_facebook(ctest_t *test) {
    look_off(test, CLUB_LIFE_TWINS_FACEBOOK);
}

static void club_life_look_off_on_instagram(ctest_t *test) {
    look_off(test, CLUB_LIFE_TWINS_INSTAGRAM);
}

static void club_life_look_off_on_viber(ctest_t *test) {
    look_off(test, CLUB_LIFE_TWINS_VIBER);
}

CTEST_SUITE("club_life_last_look",
            {"a_day_made_quiet", club_life_look_a_day_made_quiet},
            {"later_than_the_limit", club_life_look_later_than_the_limit},
            {"off_on_telegram", club_life_look_off_on_telegram},
            {"off_on_google", club_life_look_off_on_google},
            {"off_on_facebook", club_life_look_off_on_facebook},
            {"off_on_instagram", club_life_look_off_on_instagram},
            {"off_on_viber", club_life_look_off_on_viber})
