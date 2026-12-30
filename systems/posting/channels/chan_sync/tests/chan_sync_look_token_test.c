#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

enum { LOOK_TOKEN_CHANNEL = 3, LOOK_TOKEN_CALL = 1073741825, LOOK_TOKEN_LIFE_S = 3599, LOOK_TOKEN_OTHER_SERVICE = 4 };

static void look_token_open(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_tokenless_channel(LOOK_TOKEN_CHANNEL, CHANNELS_SERVICE_BUSINESS, EDITORIAL_CLASS_LISTING, 0));
}

static void look_token_look(ctest_t *test, uint8_t service, uint8_t outcome) {
    outcall_done done = bench_make_done(LOOK_TOKEN_CALL, service, CHANNELS_OP_CHECK, outcome);
    CHECK(test, bench_answer(&done));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0u);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0u);
}

static outcall_want look_token_tick(ctest_t *test, uint32_t missed, uint32_t wants) {
    outcall_want want = {0};
    CHECK(test, bench_tick(missed));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), wants);
    if (wants == 0) return want;
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_TOKEN_REFRESH);
    return want;
}

static void look_token_answer(ctest_t *test, const outcall_want *want, uint8_t outcome, uint16_t status) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED};
    outcall_done done = bench_make_done(want->call, CHANNELS_SERVICE_BUSINESS, CHANNELS_OP_TOKEN_REFRESH, outcome);
    if (outcome == OUTCALL_OUTCOME_OK) {
        arg.flags |= CHANNELS_DONE_FLAG_CAPTURED;
        arg.expires_in_s = LOOK_TOKEN_LIFE_S;
    }
    done.http_status = status;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
}

static void look_token_fetched(ctest_t *test, uint32_t missed) {
    outcall_want want = look_token_tick(test, missed, 1);
    look_token_answer(test, &want, OUTCALL_OUTCOME_OK, 200);
}

static void t_look_token_a_look_without_a_token_fetches_one(ctest_t *test) {
    static const uint8_t outcomes[2] = {OUTCALL_OUTCOME_NOT_CONFIGURED, OUTCALL_OUTCOME_UNAUTHORIZED};
    for (uint32_t index = 0; index < 2u; index++) {
        look_token_open(test);
        (void)look_token_tick(test, 0, 0);
        look_token_look(test, CHANNELS_SERVICE_BUSINESS, outcomes[index]);
        look_token_fetched(test, 0);
        (void)look_token_tick(test, 0, 0);
        (void)look_token_tick(test, 7200, 0);
    }
}

static void t_look_token_an_old_token_is_replaced_at_most_once_a_minute(ctest_t *test) {
    look_token_open(test);
    look_token_look(test, CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_NOT_CONFIGURED);
    look_token_fetched(test, 0);
    look_token_look(test, CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_UNAUTHORIZED);
    (void)look_token_tick(test, 0, 0);
    (void)look_token_tick(test, 56, 0);
    look_token_fetched(test, 1);
}

static void t_look_token_a_refused_key_stops_with_one_alert(ctest_t *test) {
    outcall_want want;
    look_token_open(test);
    look_token_look(test, CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_NOT_CONFIGURED);
    want = look_token_tick(test, 0, 1);
    look_token_answer(test, &want, OUTCALL_OUTCOME_UNAUTHORIZED, 400);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 1u);
    for (uint32_t hour = 0; hour < 5u; hour++) {
        look_token_look(test, CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_NOT_CONFIGURED);
        (void)look_token_tick(test, 3600, 0);
    }
    CHECK(test, bench_set_switch(LOOK_TOKEN_CHANNEL, 1));
    look_token_look(test, CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_NOT_CONFIGURED);
    look_token_fetched(test, 0);
}

static void t_look_token_a_side_that_is_down_is_asked_by_the_next_look(ctest_t *test) {
    outcall_want want;
    look_token_open(test);
    look_token_look(test, CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_NOT_CONFIGURED);
    want = look_token_tick(test, 0, 1);
    look_token_answer(test, &want, OUTCALL_OUTCOME_UNKNOWN, 503);
    (void)look_token_tick(test, 0, 0);
    (void)look_token_tick(test, 7200, 0);
    look_token_look(test, CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_NOT_CONFIGURED);
    look_token_fetched(test, 0);
}

static void t_look_token_a_switched_off_channel_still_looks(ctest_t *test) {
    look_token_open(test);
    CHECK(test, bench_set_switch(LOOK_TOKEN_CHANNEL, 0));
    look_token_look(test, CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_NOT_CONFIGURED);
    look_token_fetched(test, 0);
}

static void t_look_token_other_answers_fetch_nothing(ctest_t *test) {
    static const uint8_t outcomes[4] = {OUTCALL_OUTCOME_OK, OUTCALL_OUTCOME_UNKNOWN, OUTCALL_OUTCOME_TIMEOUT,
                                        OUTCALL_OUTCOME_LIMITED};
    look_token_open(test);
    CHECK(test, bench_add_channel(4, LOOK_TOKEN_OTHER_SERVICE, EDITORIAL_CLASS_LISTING, 0));
    for (uint32_t index = 0; index < 4u; index++) {
        look_token_look(test, CHANNELS_SERVICE_BUSINESS, outcomes[index]);
        (void)look_token_tick(test, 60, 0);
    }
    look_token_look(test, LOOK_TOKEN_OTHER_SERVICE, OUTCALL_OUTCOME_UNAUTHORIZED);
    (void)look_token_tick(test, 60, 0);
}

static void t_look_token_a_restart_forgets_the_wish(ctest_t *test) {
    look_token_open(test);
    look_token_look(test, CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK(test, chan_sync_bench_start(2));
    (void)look_token_tick(test, 0, 0);
    (void)look_token_tick(test, 3600, 0);
    look_token_look(test, CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_NOT_CONFIGURED);
    look_token_fetched(test, 0);
}

static void t_look_token_the_wish_wakes_the_channel(ctest_t *test) {
    look_token_open(test);
    (void)look_token_tick(test, 0, 0);
    look_token_look(test, CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, chan_sync_bench_book()->wake_s, 0);
    look_token_look(test, CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK_EQ_U64(test, chan_sync_bench_book()->wake_s, 1);
}

static void t_look_token_a_channel_that_stops_meanwhile_fetches_nothing(ctest_t *test) {
    channels_alert stop = {.channel = LOOK_TOKEN_CHANNEL, .reason = CHANNELS_ALERT_REPEATED_FAILURE, .failure_count = 5u, .stopped = 1u};
    look_token_open(test);
    look_token_look(test, CHANNELS_SERVICE_BUSINESS, OUTCALL_OUTCOME_NOT_CONFIGURED);
    CHECK(test, chan_sync_bench_fold(CHANNELS_ALERT, &stop, sizeof stop));
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[LOOK_TOKEN_CHANNEL - 1].halted, 1);
    (void)look_token_tick(test, 0, 0);
    (void)look_token_tick(test, 3600, 0);
}

CTEST_SUITE("chan_sync_look_token",
            {"a_look_without_a_token_fetches_one", t_look_token_a_look_without_a_token_fetches_one},
            {"an_old_token_is_replaced_at_most_once_a_minute", t_look_token_an_old_token_is_replaced_at_most_once_a_minute},
            {"a_refused_key_stops_with_one_alert", t_look_token_a_refused_key_stops_with_one_alert},
            {"a_side_that_is_down_is_asked_by_the_next_look", t_look_token_a_side_that_is_down_is_asked_by_the_next_look},
            {"the_wish_wakes_the_channel", t_look_token_the_wish_wakes_the_channel},
            {"a_channel_that_stops_meanwhile_fetches_nothing", t_look_token_a_channel_that_stops_meanwhile_fetches_nothing},
            {"a_switched_off_channel_still_looks", t_look_token_a_switched_off_channel_still_looks},
            {"other_answers_fetch_nothing", t_look_token_other_answers_fetch_nothing},
            {"a_restart_forgets_the_wish", t_look_token_a_restart_forgets_the_wish})
