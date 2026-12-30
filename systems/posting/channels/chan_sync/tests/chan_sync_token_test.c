#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

enum {
    TOKEN_CHANNEL = 3,
    TOKEN_OTHER_CHANNEL = 6,
    TOKEN_LIFE_S = 3599,
    TOKEN_NO_CALL = 0
};

static void chan_sync_token_open(ctest_t *test, uint8_t outcome_class) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_tokenless_channel(TOKEN_CHANNEL, CHANNELS_SERVICE_BUSINESS, outcome_class, 0));
    CHECK(test, bench_set_switch(TOKEN_CHANNEL, 1));
}

static outcall_want chan_sync_token_wanted(ctest_t *test, uint16_t operation) {
    outcall_want want = {0};
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), operation == TOKEN_NO_CALL ? 0u : 1u);
    if (operation == TOKEN_NO_CALL) return want;
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, operation);
    return want;
}

static outcall_want chan_sync_token_tick(ctest_t *test, uint32_t missed, uint16_t operation) {
    CHECK(test, bench_tick(missed));
    return chan_sync_token_wanted(test, operation);
}

static void chan_sync_token_answer(ctest_t *test, const outcall_want *want, uint8_t outcome, uint16_t status) {
    channels_done_arg arg = {.flags = status != 0 ? CHANNELS_DONE_FLAG_EXCHANGED : CHANNELS_DONE_FLAG_NOT_SENT};
    outcall_done done = bench_make_done(want->call, CHANNELS_SERVICE_BUSINESS, want->operation, outcome);
    if (want->operation == CHANNELS_OP_TOKEN_REFRESH && outcome == OUTCALL_OUTCOME_OK) {
        arg.flags |= CHANNELS_DONE_FLAG_CAPTURED;
        arg.expires_in_s = TOKEN_LIFE_S;
    }
    if (status == 401) arg.flags |= CHANNELS_DONE_FLAG_REFRESH;
    done.http_status = status;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
}

static void chan_sync_token_give_after(ctest_t *test, uint32_t missed) {
    outcall_want refresh = chan_sync_token_tick(test, missed, CHANNELS_OP_TOKEN_REFRESH);
    chan_sync_token_answer(test, &refresh, OUTCALL_OUTCOME_OK, 200);
}

static void chan_sync_token_give(ctest_t *test) {
    chan_sync_token_give_after(test, 0);
}

static void chan_sync_token_queue(ctest_t *test, uint32_t num) {
    CHECK(test, bench_queue_pub(num, TOKEN_CHANNEL, EDITORIAL_MODE_API));
}

static void chan_sync_token_send(ctest_t *test, uint32_t num) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    channels_call_arg arg;
    outcall_want want = chan_sync_token_tick(test, 0, CHANNELS_OP_SEND);
    bench_make_id(pub_id, num);
    memcpy(&arg, want.arg, sizeof arg);
    CHECK_EQ_MEM(test, arg.pub_id, 16, pub_id, 16);
    chan_sync_token_answer(test, &want, OUTCALL_OUTCOME_OK, 200);
}

static const chan_sync_channel *chan_sync_token_channel(void) {
    return chan_sync_channel_of(chan_sync_bench_book(), TOKEN_CHANNEL);
}

static channels_ended chan_sync_token_ended(ctest_t *test) {
    channels_ended ended = {0};
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 1u);
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    return ended;
}

static void chan_sync_token_expect_stop(ctest_t *test, uint8_t reason) {
    channels_alert alert = {0};
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 1u);
    CHECK(test, bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, reason);
    CHECK_EQ_U64(test, alert.stopped, 1u);
    CHECK_EQ_U64(test, chan_sync_token_channel()->halted, 1u);
}

static void t_chan_sync_token_is_asked_before_the_first_send(ctest_t *test) {
    outcall_want refresh;
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    refresh = chan_sync_token_tick(test, 0, CHANNELS_OP_TOKEN_REFRESH);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), TOKEN_CHANNEL).total, 1u);
    (void)chan_sync_token_tick(test, 0, TOKEN_NO_CALL);
    chan_sync_token_answer(test, &refresh, OUTCALL_OUTCOME_OK, 200);
    CHECK_EQ_U64(test, chan_sync_token_ended(test).wait_s, 3599u);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0u);
    chan_sync_token_send(test, 10u);
    (void)chan_sync_token_tick(test, 0, TOKEN_NO_CALL);
}

static void t_chan_sync_token_serves_the_next_posts_until_five_minutes_before_its_end(ctest_t *test) {
    int64_t asked_utc;
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    chan_sync_token_give(test);
    asked_utc = chan_sync_token_channel()->last_refresh_utc;
    chan_sync_token_send(test, 10u);
    chan_sync_token_queue(test, 11u);
    bench_set_time_s(asked_utc + 3297);
    chan_sync_token_send(test, 11u);
    chan_sync_token_queue(test, 12u);
    bench_set_time_s(asked_utc + 3298);
    chan_sync_token_give(test);
    chan_sync_token_send(test, 12u);
}

static void t_chan_sync_token_is_asked_again_after_a_restart(ctest_t *test) {
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    chan_sync_token_give(test);
    chan_sync_token_send(test, 10u);
    CHECK(test, chan_sync_bench_start(2));
    chan_sync_token_queue(test, 11u);
    (void)chan_sync_token_tick(test, 0, TOKEN_NO_CALL);
    (void)chan_sync_token_tick(test, 55, TOKEN_NO_CALL);
    chan_sync_token_give_after(test, 1);
    chan_sync_token_send(test, 11u);
}

static void t_chan_sync_token_is_asked_before_a_check(ctest_t *test) {
    outcall_want check;
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    chan_sync_token_give(test);
    (void)chan_sync_token_tick(test, 0, CHANNELS_OP_SEND);
    CHECK(test, bench_leaves(TOKEN_CHANNEL));
    CHECK(test, chan_sync_bench_start(2));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_tick(58));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0u);
    chan_sync_token_give(test);
    check = chan_sync_token_tick(test, 0, CHANNELS_OP_CHECK);
    CHECK_EQ_U64(test, check.service, CHANNELS_SERVICE_BUSINESS);
}

static void chan_sync_token_refuse(ctest_t *test, uint8_t outcome, uint16_t status, uint8_t reason) {
    outcall_want refresh;
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    refresh = chan_sync_token_tick(test, 0, CHANNELS_OP_TOKEN_REFRESH);
    chan_sync_token_answer(test, &refresh, outcome, status);
    CHECK_EQ_U64(test, chan_sync_token_ended(test).result, CHANNELS_RESULT_AUTH_REFUSED);
    chan_sync_token_expect_stop(test, reason);
    for (uint32_t hour = 0; hour < 5u; hour++) (void)chan_sync_token_tick(test, 3600, TOKEN_NO_CALL);
    CHECK(test, bench_set_switch(TOKEN_CHANNEL, 1));
    chan_sync_token_give(test);
    chan_sync_token_send(test, 10u);
}

static void t_chan_sync_token_refused_stops_until_a_person_switches_on(ctest_t *test) {
    chan_sync_token_refuse(test, OUTCALL_OUTCOME_UNAUTHORIZED, 400, CHANNELS_ALERT_AUTH_EXPIRED);
    chan_sync_token_refuse(test, OUTCALL_OUTCOME_UNAUTHORIZED, 401, CHANNELS_ALERT_AUTH_EXPIRED);
    chan_sync_token_refuse(test, OUTCALL_OUTCOME_NOT_CONFIGURED, 0, CHANNELS_ALERT_NOT_CONFIGURED);
    chan_sync_token_refuse(test, OUTCALL_OUTCOME_BAD_ANSWER, 200, CHANNELS_ALERT_AUTH_EXPIRED);
}

static void chan_sync_token_fail(ctest_t *test, uint8_t outcome, uint16_t status, uint32_t wait_s) {
    outcall_want refresh = chan_sync_token_wanted(test, CHANNELS_OP_TOKEN_REFRESH);
    channels_ended ended;
    chan_sync_token_answer(test, &refresh, outcome, status);
    ended = chan_sync_token_ended(test);
    CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_RETRY);
    CHECK_EQ_U64(test, ended.wait_s, wait_s);
}

static void chan_sync_token_wait_out(ctest_t *test, uint32_t wait_s) {
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0u);
    CHECK_EQ_U64(test, chan_sync_token_channel()->halted, 0u);
    (void)chan_sync_token_tick(test, 0, TOKEN_NO_CALL);
    (void)chan_sync_token_tick(test, wait_s - 2u, TOKEN_NO_CALL);
    CHECK(test, bench_tick(0));
}

static void t_chan_sync_token_side_down_waits_and_asks_again(ctest_t *test) {
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    CHECK(test, bench_tick(0));
    chan_sync_token_fail(test, OUTCALL_OUTCOME_UNREACHABLE, 0, 60);
    chan_sync_token_wait_out(test, 60);
    chan_sync_token_fail(test, OUTCALL_OUTCOME_UNKNOWN, 503, 120);
    chan_sync_token_wait_out(test, 120);
    chan_sync_token_fail(test, OUTCALL_OUTCOME_TIMEOUT, 0, 240);
    chan_sync_token_wait_out(test, 240);
    chan_sync_token_fail(test, OUTCALL_OUTCOME_LOST, 0, 480);
    chan_sync_token_wait_out(test, 480);
    chan_sync_token_answer(test, &(outcall_want){.call = chan_sync_token_wanted(test, CHANNELS_OP_TOKEN_REFRESH).call,
                                       .operation = CHANNELS_OP_TOKEN_REFRESH}, OUTCALL_OUTCOME_OK, 200);
    CHECK_EQ_U64(test, chan_sync_token_channel()->fail_streak, 0u);
    chan_sync_token_send(test, 10u);
}

static void t_chan_sync_token_side_down_five_times_stops_with_one_alert(ctest_t *test) {
    static const uint32_t waits[4] = {60, 120, 240, 480};
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    CHECK(test, bench_tick(0));
    for (uint32_t index = 0; index < 4u; index++) {
        chan_sync_token_fail(test, OUTCALL_OUTCOME_UNKNOWN, 500, waits[index]);
        chan_sync_token_wait_out(test, waits[index]);
    }
    chan_sync_token_fail(test, OUTCALL_OUTCOME_BAD_ANSWER, 0, 900);
    chan_sync_token_expect_stop(test, CHANNELS_ALERT_REPEATED_FAILURE);
    (void)chan_sync_token_tick(test, 0, TOKEN_NO_CALL);
    (void)chan_sync_token_tick(test, 3600, TOKEN_NO_CALL);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), TOKEN_CHANNEL).halted, 1u);
    CHECK(test, bench_set_switch(TOKEN_CHANNEL, 1));
    chan_sync_token_give(test);
    chan_sync_token_send(test, 10u);
}

static void t_chan_sync_token_limited_waits_as_told(ctest_t *test) {
    outcall_want refresh;
    outcall_done done;
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    refresh = chan_sync_token_tick(test, 0, CHANNELS_OP_TOKEN_REFRESH);
    chan_sync_token_answer(test, &refresh, OUTCALL_OUTCOME_LIMITED, 429);
    CHECK_EQ_U64(test, chan_sync_token_ended(test).result, CHANNELS_RESULT_RATE_LIMITED);
    chan_sync_token_wait_out(test, 360);
    refresh = chan_sync_token_wanted(test, CHANNELS_OP_TOKEN_REFRESH);
    done = bench_make_done(refresh.call, CHANNELS_SERVICE_BUSINESS, CHANNELS_OP_TOKEN_REFRESH, OUTCALL_OUTCOME_LIMITED);
    done.attempts = 0;
    CHECK(test, bench_answer(&done));
    CHECK_EQ_U64(test, chan_sync_token_ended(test).result, CHANNELS_RESULT_QUEUE_BUSY);
    CHECK_EQ_U64(test, chan_sync_token_channel()->halted, 0u);
    (void)chan_sync_token_tick(test, 0, TOKEN_NO_CALL);
    (void)chan_sync_token_tick(test, 57, TOKEN_NO_CALL);
    chan_sync_token_give(test);
    chan_sync_token_send(test, 10u);
}

static void t_chan_sync_token_restart_while_asking_asks_again_without_an_alert(ctest_t *test) {
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    (void)chan_sync_token_tick(test, 0, CHANNELS_OP_TOKEN_REFRESH);
    CHECK(test, bench_leaves(TOKEN_CHANNEL));
    CHECK(test, chan_sync_bench_start(2));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0u);
    CHECK_EQ_U64(test, chan_sync_token_channel()->halted, 0u);
    (void)chan_sync_token_tick(test, 0, TOKEN_NO_CALL);
    (void)chan_sync_token_tick(test, 56, TOKEN_NO_CALL);
    chan_sync_token_give_after(test, 1);
    chan_sync_token_send(test, 10u);
}

static void t_chan_sync_token_restart_before_the_question_left_does_not_ask_twice(ctest_t *test) {
    outcall_want refresh;
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    refresh = chan_sync_token_tick(test, 0, CHANNELS_OP_TOKEN_REFRESH);
    CHECK(test, chan_sync_bench_start(2));
    (void)chan_sync_token_tick(test, 600, TOKEN_NO_CALL);
    chan_sync_token_answer(test, &refresh, OUTCALL_OUTCOME_OK, 200);
    chan_sync_token_send(test, 10u);
}

static void t_chan_sync_token_lost_by_a_restart_is_asked_again_for_a_waiting_send(ctest_t *test) {
    outcall_want want;
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    chan_sync_token_give(test);
    want = chan_sync_token_tick(test, 0, CHANNELS_OP_SEND);
    CHECK(test, chan_sync_bench_start(2));
    chan_sync_token_answer(test, &want, OUTCALL_OUTCOME_NOT_CONFIGURED, 0);
    CHECK_EQ_U64(test, chan_sync_token_ended(test).result, CHANNELS_RESULT_QUEUE_BUSY);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0u);
    CHECK(test, bench_tick(60));
    chan_sync_token_give(test);
    want = chan_sync_token_tick(test, 0, CHANNELS_OP_SEND);
    chan_sync_token_answer(test, &want, OUTCALL_OUTCOME_NOT_CONFIGURED, 0);
    chan_sync_token_expect_stop(test, CHANNELS_ALERT_NOT_CONFIGURED);
}

static void t_chan_sync_token_gone_from_the_driver_is_asked_once_more(ctest_t *test) {
    outcall_want want;
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    chan_sync_token_give(test);
    chan_sync_token_send(test, 10u);
    chan_sync_token_queue(test, 11u);
    CHECK(test, bench_tick(60));
    want = chan_sync_token_wanted(test, CHANNELS_OP_SEND);
    chan_sync_token_answer(test, &want, OUTCALL_OUTCOME_NOT_CONFIGURED, 0);
    CHECK_EQ_U64(test, chan_sync_token_ended(test).result, CHANNELS_RESULT_QUEUE_BUSY);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0u);
    CHECK_EQ_U64(test, chan_sync_token_channel()->fail_streak, 0u);
    (void)chan_sync_token_tick(test, 0, TOKEN_NO_CALL);
    chan_sync_token_give(test);
    want = chan_sync_token_tick(test, 0, CHANNELS_OP_SEND);
    chan_sync_token_answer(test, &want, OUTCALL_OUTCOME_NOT_CONFIGURED, 0);
    chan_sync_token_expect_stop(test, CHANNELS_ALERT_NOT_CONFIGURED);
    (void)chan_sync_token_tick(test, 3600, TOKEN_NO_CALL);
}

static void t_chan_sync_token_gone_before_a_check_keeps_the_check(ctest_t *test) {
    outcall_want want;
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    chan_sync_token_give(test);
    chan_sync_token_send(test, 10u);
    chan_sync_token_queue(test, 11u);
    want = chan_sync_token_tick(test, 0, CHANNELS_OP_SEND);
    chan_sync_token_answer(test, &want, OUTCALL_OUTCOME_LOST, 0);
    (void)chan_sync_token_tick(test, 0, TOKEN_NO_CALL);
    CHECK(test, bench_tick(59));
    want = chan_sync_token_wanted(test, CHANNELS_OP_CHECK);
    chan_sync_token_answer(test, &want, OUTCALL_OUTCOME_NOT_CONFIGURED, 0);
    (void)chan_sync_token_tick(test, 0, TOKEN_NO_CALL);
    chan_sync_token_give(test);
    (void)chan_sync_token_tick(test, 0, CHANNELS_OP_CHECK);
}

static void t_chan_sync_token_two_channels_ask_one_after_the_other(ctest_t *test) {
    outcall_want first;
    channels_call_arg arg;
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    CHECK(test, bench_add_tokenless_channel(TOKEN_OTHER_CHANNEL, CHANNELS_SERVICE_BUSINESS, EDITORIAL_CLASS_LISTING, 0));
    CHECK(test, bench_set_switch(TOKEN_OTHER_CHANNEL, 1));
    chan_sync_token_queue(test, 10u);
    CHECK(test, bench_queue_pub(11u, TOKEN_OTHER_CHANNEL, EDITORIAL_MODE_API));
    first = chan_sync_token_tick(test, 0, CHANNELS_OP_TOKEN_REFRESH);
    (void)chan_sync_token_tick(test, 0, TOKEN_NO_CALL);
    chan_sync_token_answer(test, &first, OUTCALL_OUTCOME_UNAUTHORIZED, 400);
    chan_sync_token_expect_stop(test, CHANNELS_ALERT_AUTH_EXPIRED);
    first = chan_sync_token_tick(test, 0, CHANNELS_OP_TOKEN_REFRESH);
    memcpy(&arg, first.arg, sizeof arg);
    CHECK_EQ_U64(test, arg.channel, TOKEN_OTHER_CHANNEL);
}

static void t_chan_sync_token_is_not_asked_for_nothing(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_tokenless_channel(TOKEN_CHANNEL, CHANNELS_SERVICE_BUSINESS, EDITORIAL_CLASS_LISTING, 0));
    chan_sync_token_queue(test, 10u);
    (void)chan_sync_token_tick(test, 0, TOKEN_NO_CALL);
    CHECK(test, bench_set_missed_limit(60));
    CHECK(test, bench_set_switch(TOKEN_CHANNEL, 1));
    CHECK(test, bench_tick(120));
    (void)chan_sync_token_wanted(test, TOKEN_NO_CALL);
    CHECK_EQ_U64(test, chan_sync_token_ended(test).result, CHANNELS_RESULT_CONTENT_REFUSED);
    (void)chan_sync_token_tick(test, 3600, TOKEN_NO_CALL);
}

static void t_chan_sync_token_clock_set_back_asks_for_a_new_one(ctest_t *test) {
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    chan_sync_token_give(test);
    chan_sync_token_send(test, 10u);
    bench_set_time_s(BENCH_BASE_TIME_S - 86400);
    chan_sync_token_queue(test, 11u);
    chan_sync_token_give(test);
    chan_sync_token_send(test, 11u);
}

static void t_chan_sync_token_expired_early_asks_again_after_the_answer(ctest_t *test) {
    outcall_want want;
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    chan_sync_token_give(test);
    chan_sync_token_send(test, 10u);
    CHECK(test, bench_tick(700));
    chan_sync_token_queue(test, 11u);
    want = chan_sync_token_tick(test, 0, CHANNELS_OP_SEND);
    chan_sync_token_answer(test, &want, OUTCALL_OUTCOME_UNAUTHORIZED, 401);
    want = chan_sync_token_tick(test, 0, CHANNELS_OP_TOKEN_REFRESH);
    chan_sync_token_answer(test, &want, OUTCALL_OUTCOME_UNKNOWN, 503);
    chan_sync_token_wait_out(test, 120);
    want = chan_sync_token_wanted(test, CHANNELS_OP_TOKEN_REFRESH);
    chan_sync_token_answer(test, &want, OUTCALL_OUTCOME_OK, 200);
    (void)chan_sync_token_tick(test, 0, CHANNELS_OP_CHECK);
}

static void t_chan_sync_token_old_log_keeps_its_stop(ctest_t *test) {
    channels_alert alert = {.channel = TOKEN_CHANNEL, .reason = CHANNELS_ALERT_AUTH_EXPIRED, .stopped = 1};
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    (void)chan_sync_token_tick(test, 0, CHANNELS_OP_TOKEN_REFRESH);
    CHECK(test, chan_sync_bench_start(2));
    CHECK(test, chan_sync_bench_fold(CHANNELS_ALERT, &alert, sizeof alert));
    (void)chan_sync_token_tick(test, 3600, TOKEN_NO_CALL);
    CHECK_EQ_U64(test, chan_sync_token_channel()->halted, 1u);
}

static void t_chan_sync_token_replay_gives_the_same_book(ctest_t *test) {
    static chan_sync_book before;
    outcall_want refresh;
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    refresh = chan_sync_token_tick(test, 0, CHANNELS_OP_TOKEN_REFRESH);
    chan_sync_token_answer(test, &refresh, OUTCALL_OUTCOME_TIMEOUT, 0);
    chan_sync_token_wait_out(test, 60);
    refresh = chan_sync_token_wanted(test, CHANNELS_OP_TOKEN_REFRESH);
    chan_sync_token_answer(test, &refresh, OUTCALL_OUTCOME_OK, 200);
    chan_sync_token_send(test, 10u);
    before = *chan_sync_bench_book();
    CHECK(test, chan_sync_bench_refold());
    CHECK_EQ_I64(test, memcmp(&before, chan_sync_bench_book(), sizeof before), 0);
}

static void chan_sync_token_answer_after_a_new_service(ctest_t *test, uint8_t outcome, uint16_t status) {
    outcall_want refresh;
    chan_sync_token_open(test, EDITORIAL_CLASS_LISTING);
    chan_sync_token_queue(test, 10u);
    refresh = chan_sync_token_tick(test, 0, CHANNELS_OP_TOKEN_REFRESH);
    CHECK(test, bench_leaves(TOKEN_CHANNEL));
    CHECK(test, bench_add_tokenless_channel(TOKEN_CHANNEL, CHANNELS_SERVICE_BROADCAST, EDITORIAL_CLASS_LISTING, 0));
    chan_sync_token_answer(test, &refresh, outcome, status);
}

static void chan_sync_token_expect_no_stop(ctest_t *test) {
    CHECK_EQ_U64(test, chan_sync_token_ended(test).result, CHANNELS_RESULT_QUEUE_BUSY);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0u);
    CHECK_EQ_U64(test, chan_sync_token_channel()->fail_streak, 0u);
    CHECK_EQ_U64(test, chan_sync_token_channel()->halted, 0u);
}

static void t_chan_sync_token_side_down_after_a_new_service_stops_nothing(ctest_t *test) {
    static const uint8_t outcomes[] = {OUTCALL_OUTCOME_UNREACHABLE, OUTCALL_OUTCOME_TIMEOUT, OUTCALL_OUTCOME_UNKNOWN, OUTCALL_OUTCOME_LOST};
    for (uint32_t index = 0; index < sizeof outcomes; index++) {
        chan_sync_token_answer_after_a_new_service(test, outcomes[index], 0);
        chan_sync_token_expect_no_stop(test);
    }
    chan_sync_token_answer_after_a_new_service(test, OUTCALL_OUTCOME_LIMITED, 429);
    chan_sync_token_expect_no_stop(test);
}

static void t_chan_sync_token_refused_after_a_new_service_stops_nothing(ctest_t *test) {
    chan_sync_token_answer_after_a_new_service(test, OUTCALL_OUTCOME_UNAUTHORIZED, 401);
    chan_sync_token_expect_no_stop(test);
}

CTEST_SUITE("chan_sync_token",
            {"lost_by_a_restart_is_asked_again_for_a_waiting_send", t_chan_sync_token_lost_by_a_restart_is_asked_again_for_a_waiting_send},
            {"restart_before_the_question_left_does_not_ask_twice", t_chan_sync_token_restart_before_the_question_left_does_not_ask_twice},
            {"is_asked_before_the_first_send", t_chan_sync_token_is_asked_before_the_first_send},
            {"serves_the_next_posts_until_five_minutes_before_its_end",
             t_chan_sync_token_serves_the_next_posts_until_five_minutes_before_its_end},
            {"is_asked_again_after_a_restart", t_chan_sync_token_is_asked_again_after_a_restart},
            {"is_asked_before_a_check", t_chan_sync_token_is_asked_before_a_check},
            {"refused_stops_until_a_person_switches_on", t_chan_sync_token_refused_stops_until_a_person_switches_on},
            {"side_down_waits_and_asks_again", t_chan_sync_token_side_down_waits_and_asks_again},
            {"side_down_five_times_stops_with_one_alert", t_chan_sync_token_side_down_five_times_stops_with_one_alert},
            {"side_down_after_a_new_service_stops_nothing", t_chan_sync_token_side_down_after_a_new_service_stops_nothing},
            {"refused_after_a_new_service_stops_nothing", t_chan_sync_token_refused_after_a_new_service_stops_nothing},
            {"limited_waits_as_told", t_chan_sync_token_limited_waits_as_told},
            {"restart_while_asking_asks_again_without_an_alert",
             t_chan_sync_token_restart_while_asking_asks_again_without_an_alert},
            {"gone_from_the_driver_is_asked_once_more", t_chan_sync_token_gone_from_the_driver_is_asked_once_more},
            {"gone_before_a_check_keeps_the_check", t_chan_sync_token_gone_before_a_check_keeps_the_check},
            {"two_channels_ask_one_after_the_other", t_chan_sync_token_two_channels_ask_one_after_the_other},
            {"is_not_asked_for_nothing", t_chan_sync_token_is_not_asked_for_nothing},
            {"clock_set_back_asks_for_a_new_one", t_chan_sync_token_clock_set_back_asks_for_a_new_one},
            {"expired_early_asks_again_after_the_answer", t_chan_sync_token_expired_early_asks_again_after_the_answer},
            {"old_log_keeps_its_stop", t_chan_sync_token_old_log_keeps_its_stop},
            {"replay_gives_the_same_book", t_chan_sync_token_replay_gives_the_same_book})
