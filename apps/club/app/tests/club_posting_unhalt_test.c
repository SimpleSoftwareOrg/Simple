#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/tests/club_life_kit.h"
#include "ctest/ctest.h"

enum {
    CLUB_UNHALT_DUE_S = 600,
    CLUB_UNHALT_WAIT_S = 900
};

static void club_unhalt_prepare(ctest_t *test) {
    for (uint32_t number = 0; number < CLUB_LIFE_SETUP_CALLS; number++) {
        CHECK(test, club_life_setup(number));
    }
}

static void club_unhalt_plan(ctest_t *test, const char *key, char post[CLUB_LIFE_POST_CHARS]) {
    CHECK(test, club_life_compose(key, CLUB_LIFE_DAY_S, post));
    CHECK(test, club_life_approve(post));
    CHECK(test, club_life_schedule(post, CLUB_UNHALT_DUE_S));
}

static void club_unhalt_wait(ctest_t *test) {
    CHECK(test, club_life_pass(CLUB_UNHALT_WAIT_S));
}

static void club_unhalt_stop_for_want_of_a_key(ctest_t *test, char post[CLUB_LIFE_POST_CHARS]) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_NOTHING));
    club_unhalt_prepare(test);
    CHECK(test, club_life_switch(true));
    club_unhalt_plan(test, "early-test", post);
    club_unhalt_wait(test);
    CHECK_EQ_U64(test, club_life_telegram.sends, 0u);
    CHECK(test, club_life_told("\"action\":\"alerts\"",
                                "do=put the key in place, then switch the channel on again"));
    CHECK(test, club_life_told("\"action\":\"waiting\"", "waiting, the channel is stopped: not configured"));
    CHECK(test, club_life_told("\"action\":\"status\",\"channel\":10", "why=not configured"));
}

static void club_unhalt_t_a_post_due_before_the_token_is_read_leaves_the_channel_usable(ctest_t *test) {
    static char early[CLUB_LIFE_POST_CHARS];
    static char later[CLUB_LIFE_POST_CHARS];
    club_unhalt_stop_for_want_of_a_key(test, early);
    CHECK(test, club_life_restart(CLUB_LIFE_HAS_KEY));
    club_unhalt_wait(test);
    CHECK_EQ_U64(test, club_life_telegram.sends, 0u);
    CHECK(test, club_life_switch(true));
    CHECK(test, strstr(club_life_reply(), "Channel 10 was stopped (not configured) and runs again now") != NULL);
    CHECK(test, club_life_told("\"action\":\"chan_setup_show\",\"channel\":10", "halted=0"));
    club_unhalt_wait(test);
    CHECK_EQ_U64(test, club_life_telegram.sends, 1u);
    CHECK(test, strstr(club_life_telegram.body, "early-test") != NULL);
    club_unhalt_plan(test, "later-test", later);
    club_unhalt_wait(test);
    club_unhalt_wait(test);
    CHECK_EQ_U64(test, club_life_telegram.sends, 2u);
    CHECK(test, strstr(club_life_telegram.body, "later-test") != NULL);
    CHECK(test, club_life_call("posting", "\"action\":\"alerts\""));
    CHECK(test, strstr(club_life_reply(), "switch the channel on again") == NULL);
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_posting_unhalt",
            {"a_post_due_before_the_token_is_read_leaves_the_channel_usable",
             club_unhalt_t_a_post_due_before_the_token_is_read_leaves_the_channel_usable})
