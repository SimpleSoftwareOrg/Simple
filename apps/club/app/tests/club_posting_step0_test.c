#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/club_inbox.h"
#include "apps/club/app/tests/club_life_kit.h"
#include "ctest/ctest.h"
#include "systems/inbox/sources/telegram_in/telegram_in.h"

enum {
    CLUB_STEP0_DUE_S = 600,
    CLUB_STEP0_WAIT_S = 900
};

static void club_step0_prepare(ctest_t *test) {
    for (uint32_t number = 0; number < CLUB_LIFE_SETUP_CALLS; number++) {
        CHECK(test, club_life_setup(number));
    }
}

static void club_step0_token_then_switch(ctest_t *test) {
    CHECK(test, club_life_restart(CLUB_LIFE_HAS_KEY));
    CHECK(test, club_life_call("posting", "\"action\":\"chan_setup_show\",\"channel\":10"));
    CHECK(test, strstr(club_life_reply(), "route=1 ids=1 switch=0 halted=0") != NULL);
    CHECK(test, club_life_switch(true));
}

static void club_step0_setup(ctest_t *test) {
    club_step0_prepare(test);
    club_step0_token_then_switch(test);
}

static void club_step0_plan(ctest_t *test, const char *key, char post[CLUB_LIFE_POST_CHARS]) {
    CHECK(test, club_life_compose(key, CLUB_LIFE_DAY_S, post));
    CHECK(test, club_life_approve(post));
    CHECK(test, club_life_schedule(post, CLUB_STEP0_DUE_S));
}

static void club_step0_wait(ctest_t *test) {
    CHECK(test, club_life_pass(CLUB_STEP0_WAIT_S));
}

static void club_step0_same_key_is_refused(ctest_t *test) {
    static const char again[] = "\"action\":\"compose\",\"key\":\"first-test\",\"channel\":10,\"lang\":\"en\",\"brand\":1,"
                                "\"start_utc\":1900000000,\"text\":\"Again\"";
    CHECK(test, !club_life_call("posting", again));
    CHECK(test, strstr(club_life_reply(), "a post with this key exists") != NULL);
}

static void club_step0_t_calls_as_written_send_one_message_and_withdraw_one(ctest_t *test) {
    static char post[CLUB_LIFE_POST_CHARS];
    CHECK(test, club_life_start(CLUB_LIFE_HAS_NOTHING));
    club_step0_setup(test);
    club_step0_plan(test, "first-test", post);
    club_step0_wait(test);
    CHECK_EQ_U64(test, club_life_telegram.sends, 1u);
    CHECK(test, strstr(club_life_telegram.body, "Test message first-test") != NULL);
    CHECK(test, strstr(club_life_telegram.body, "-1009998887776") != NULL);
    CHECK(test, club_life_show(post));
    CHECK(test, strstr(club_life_reply(), "live") != NULL);
    club_step0_same_key_is_refused(test);
    CHECK(test, club_life_withdraw(post));
    club_step0_wait(test);
    CHECK_EQ_U64(test, club_life_telegram.deletes, 1u);
    CHECK_EQ_U64(test, club_life_telegram.sends, 1u);
    CHECK(test, club_life_show(post));
    CHECK(test, club_sim_stopped());
}

static void club_step0_t_switch_off_holds_the_post_until_switched_on(ctest_t *test) {
    static char post[CLUB_LIFE_POST_CHARS];
    CHECK(test, club_life_start(CLUB_LIFE_HAS_NOTHING));
    club_step0_setup(test);
    CHECK(test, club_life_compose("switch-test", CLUB_LIFE_DAY_S, post));
    CHECK(test, club_life_approve(post));
    CHECK(test, club_life_switch(false));
    CHECK(test, club_life_schedule(post, CLUB_STEP0_DUE_S));
    club_step0_wait(test);
    CHECK_EQ_U64(test, club_life_telegram.sends, 0u);
    CHECK(test, club_life_show(post));
    CHECK(test, club_life_switch(true));
    club_step0_wait(test);
    CHECK_EQ_U64(test, club_life_telegram.sends, 1u);
    CHECK(test, club_life_show(post));
    CHECK(test, club_sim_stopped());
}

static void club_step0_t_restart_before_the_due_time_sends_once(ctest_t *test) {
    static char post[CLUB_LIFE_POST_CHARS];
    CHECK(test, club_life_start(CLUB_LIFE_HAS_NOTHING));
    club_step0_setup(test);
    club_step0_plan(test, "restart-test", post);
    CHECK(test, club_life_restart(CLUB_LIFE_HAS_KEY));
    CHECK_EQ_U64(test, club_life_telegram.sends, 0u);
    club_step0_wait(test);
    CHECK_EQ_U64(test, club_life_telegram.sends, 1u);
    CHECK(test, club_life_restart(CLUB_LIFE_HAS_KEY));
    club_step0_wait(test);
    CHECK_EQ_U64(test, club_life_telegram.sends, 1u);
    CHECK(test, club_sim_stopped());
}

static void club_step0_quiet(ctest_t *test) {
    uint32_t bytes = 0u;
    const telegram_in_poll *poll;
    club_step0_wait(test);
    poll = hostsim_state(&club_sim_host, CLUB_INBOX, "sources.telegram_in", &bytes);
    CHECK(test, poll != NULL && poll->disabled == 1u && poll->call == 0u);
    CHECK_EQ_U64(test, club_life_telegram.polls, 0u);
}

static void club_step0_t_inbox_never_polls_when_the_token_appears(ctest_t *test) {
    CHECK(test, club_life_start(CLUB_LIFE_HAS_NOTHING));
    club_step0_quiet(test);
    CHECK(test, club_life_restart(CLUB_LIFE_HAS_KEY));
    club_step0_quiet(test);
    CHECK(test, club_life_call("inbox", "\"action\":\"source_settings\""));
    CHECK(test, strstr(club_life_reply(), "\\\"telegram\\\":{\\\"enabled\\\":0") != NULL);
    CHECK(test, club_life_call("inbox", "\"action\":\"source_set\",\"source\":\"telegram\",\"enabled\":false"));
    CHECK(test, club_life_restart(CLUB_LIFE_HAS_KEY));
    club_step0_quiet(test);
    CHECK(test, club_sim_stopped());
}

CTEST_SUITE("club_posting_step0",
            {"calls_as_written_send_one_message_and_withdraw_one", club_step0_t_calls_as_written_send_one_message_and_withdraw_one},
            {"switch_off_holds_the_post_until_switched_on", club_step0_t_switch_off_holds_the_post_until_switched_on},
            {"restart_before_the_due_time_sends_once", club_step0_t_restart_before_the_due_time_sends_once},
            {"inbox_never_polls_when_the_token_appears", club_step0_t_inbox_never_polls_when_the_token_appears})
