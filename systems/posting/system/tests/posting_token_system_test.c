#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/system/tests/posting_approval_kit.h"

enum {
    TOKEN_SYS_CHANNEL = 3,
    TOKEN_SYS_NO_SECRET = 6,
    TOKEN_SYS_SOON = POSTING_BENCH_START_UTC + 50
};

typedef struct token_sys_fault {
    uint16_t status;
    uint8_t outcome;
    uint8_t reserved[5];
    const char *word;
    const char *step;
} token_sys_fault;

static const token_sys_fault token_sys_faults[4] = {
    {.status = 400, .word = "the refresh token was refused: it has run out or was taken back",
     .step = "sign in at the platform again and put the new refresh token in place, then switch the channel on again"},
    {.status = 401,
     .word = "the client id or the client secret was refused, or the refresh token belongs to another client id",
     .step = "put the client id, the client secret and the refresh token of one sign-in in place, then switch the channel on again"},
    {.outcome = TOKEN_SYS_NO_SECRET, .word = "a key is missing: the client id, the client secret or the refresh token",
     .step = "put the client id, the client secret and the refresh token in place, then switch the channel on again"},
    {.status = 200, .word = "the platform gave no access token",
     .step = "check the client id, the client secret and the refresh token, then switch the channel on again"}
};

static const char token_sys_live[] =
    "{\"name\":\"accounts/100001/locations/200002/localPosts/live41\",\"state\":\"LIVE\"}";

static void token_sys_tick(ctest_t *test, uint32_t advance_s) {
    CHECK_EQ_I64(test, e2e_tick_channels_only(approval_kit_bench(), advance_s), EVSTEP_DONE);
}

static void token_sys_expect(ctest_t *test, uint32_t token_calls, uint32_t other_calls) {
    CHECK_EQ_U64(test, e2e_count_token_calls(approval_kit_bench()), token_calls);
    CHECK_EQ_U64(test, approval_kit_calls(), other_calls);
}

static void token_sys_ask(ctest_t *test) {
    approval_kit_open(test, TOKEN_SYS_CHANNEL, 0);
    approval_kit_schedule(test, TOKEN_SYS_CHANNEL, TOKEN_SYS_SOON);
    token_sys_tick(test, 1);
    token_sys_expect(test, 1, 0);
}

static void token_sys_give(ctest_t *test) {
    CHECK_EQ_I64(test, e2e_give_token(approval_kit_bench()), EVSTEP_DONE);
    token_sys_tick(test, 1);
}

static void token_sys_answer(ctest_t *test, uint16_t status, uint8_t outcome) {
    e2e_answer_spec answer = {.status = status, .outcome = outcome, .exchanged = status != 0 ? 1u : 0u, .body = "{}"};
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
}

static void token_sys_goes_live(ctest_t *test, uint32_t token_calls) {
    token_sys_expect(test, token_calls, 1);
    CHECK(test, e2e_area_has_request_text(approval_kit_bench(), "/localPosts"));
    approval_kit_answer(test, token_sys_live);
    CHECK_EQ_U64(test, approval_kit_count(EDITORIAL_PUB_LIVE), 1);
    token_sys_tick(test, 7200);
    token_sys_expect(test, token_calls, 1);
}

static uint32_t token_sys_open_alerts(void) {
    return posting_alerts_active(posting_bench_alerts(approval_kit_bench()));
}

static void t_token_sys_the_post_leaves_right_after_its_token(ctest_t *test) {
    token_sys_ask(test);
    token_sys_give(test);
    token_sys_goes_live(test, 1);
    CHECK_EQ_U64(test, token_sys_open_alerts(), 0);
}

static void token_sys_change(ctest_t *test, uint32_t change) {
    if (change == 0) approval_kit_event(test, APPROVAL_KIT_START, 3);
    if (change == 1) approval_kit_event(test, APPROVAL_KIT_START + 3600, 1);
    if (change == 2) approval_kit_remove_event(test);
    if (change == 3) CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    if (change == 4) CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), TOKEN_SYS_CHANNEL, 0), EVSTEP_DONE);
}

static void t_token_sys_a_change_while_the_token_is_on_its_way_stops_the_post(ctest_t *test) {
    for (uint32_t change = 0; change < 5u; change++) {
        token_sys_ask(test);
        token_sys_change(test, change);
        token_sys_give(test);
        token_sys_tick(test, 600);
        token_sys_expect(test, 1, 0);
    }
}

static void t_token_sys_a_side_that_is_down_delays_the_post(ctest_t *test) {
    token_sys_ask(test);
    token_sys_answer(test, 503, 0);
    token_sys_tick(test, 1);
    token_sys_tick(test, 57);
    token_sys_expect(test, 1, 0);
    token_sys_tick(test, 1);
    token_sys_expect(test, 2, 0);
    CHECK_EQ_U64(test, token_sys_open_alerts(), 0);
    token_sys_give(test);
    token_sys_goes_live(test, 2);
}

static void t_token_sys_a_restart_costs_one_more_token(ctest_t *test) {
    token_sys_ask(test);
    CHECK_EQ_I64(test, e2e_give_token(approval_kit_bench()), EVSTEP_DONE);
    approval_kit_restart(test);
    token_sys_tick(test, 61);
    token_sys_expect(test, 2, 0);
    CHECK_EQ_U64(test, token_sys_open_alerts(), 0);
    token_sys_give(test);
    token_sys_goes_live(test, 2);
}

static void t_token_sys_a_lost_answer_is_looked_up_not_sent_again(ctest_t *test) {
    const chan_sync_item *item;
    token_sys_ask(test);
    token_sys_give(test);
    token_sys_expect(test, 1, 1);
    approval_kit_restart(test);
    token_sys_tick(test, 1);
    token_sys_tick(test, 61);
    token_sys_expect(test, 2, 1);
    token_sys_give(test);
    token_sys_expect(test, 2, 2);
    item = chan_sync_in_flight(posting_bench_sync(approval_kit_bench()), TOKEN_SYS_CHANNEL);
    CHECK(test, item != NULL && item->operation == CHANNELS_OP_CHECK);
}

static void token_sys_says(ctest_t *test, const token_sys_fault *fault) {
    char words[256];
    (void)snprintf(words, sizeof words, "waiting, the channel is stopped: %s", fault->word);
    CHECK_EQ_U64(test, token_sys_open_alerts(), 1);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says(fault->word));
    CHECK(test, approval_kit_says(fault->step));
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING_ALL, "{}"));
    CHECK(test, approval_kit_says("channels_halted"));
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_SHOW, ""));
    CHECK(test, approval_kit_says(words));
}

static void t_token_sys_a_refused_key_stops_with_one_alert_that_names_it(ctest_t *test) {
    for (uint32_t index = 0; index < 4u; index++) {
        token_sys_ask(test);
        token_sys_answer(test, token_sys_faults[index].status, token_sys_faults[index].outcome);
        token_sys_says(test, &token_sys_faults[index]);
        token_sys_tick(test, 7000);
        token_sys_expect(test, 1, 0);
        CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), TOKEN_SYS_CHANNEL, 1), EVSTEP_DONE);
        CHECK_EQ_U64(test, token_sys_open_alerts(), 0);
        token_sys_tick(test, 1);
        token_sys_expect(test, 2, 0);
        token_sys_give(test);
        token_sys_goes_live(test, 2);
    }
}

CTEST_SUITE("posting_token_system",
            {"the_post_leaves_right_after_its_token", t_token_sys_the_post_leaves_right_after_its_token},
            {"a_change_while_the_token_is_on_its_way_stops_the_post",
             t_token_sys_a_change_while_the_token_is_on_its_way_stops_the_post},
            {"a_side_that_is_down_delays_the_post", t_token_sys_a_side_that_is_down_delays_the_post},
            {"a_restart_costs_one_more_token", t_token_sys_a_restart_costs_one_more_token},
            {"a_lost_answer_is_looked_up_not_sent_again", t_token_sys_a_lost_answer_is_looked_up_not_sent_again},
            {"a_refused_key_stops_with_one_alert_that_names_it",
             t_token_sys_a_refused_key_stops_with_one_alert_that_names_it})
