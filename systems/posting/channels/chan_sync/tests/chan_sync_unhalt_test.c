#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

static void chan_sync_unhalt_open(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(1u, 1u, EDITORIAL_CLASS_RECORD_ONLY, 0));
    CHECK(test, bench_set_switch(1u, 1u));
}

static const chan_sync_channel *chan_sync_unhalt_channel(void) {
    return chan_sync_channel_of(chan_sync_bench_book(), 1u);
}

static uint32_t chan_sync_unhalt_queued(void) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < CHAN_SYNC_QUEUE_CAP; index++) {
        if (chan_sync_bench_book()->items[index].phase != CHAN_PHASE_FREE) found++;
    }
    return found;
}

static uint32_t chan_sync_unhalt_next_call(ctest_t *test) {
    outcall_want want;
    memset(&want, 0, sizeof want);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1u);
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_SEND);
    return want.call;
}

static void chan_sync_unhalt_answer(ctest_t *test, uint32_t call, uint8_t outcome, uint16_t status) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED};
    outcall_done done = bench_make_done(call, 1u, CHANNELS_OP_SEND, outcome);
    if (outcome == OUTCALL_OUTCOME_NOT_CONFIGURED) { arg.flags = CHANNELS_DONE_FLAG_NOT_SENT; done.attempts = 0; }
    done.http_status = status;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
}

static void chan_sync_unhalt_expect(ctest_t *test, uint8_t halted, uint8_t reason) {
    CHECK_EQ_U64(test, chan_sync_unhalt_channel()->halted, halted);
    CHECK_EQ_U64(test, chan_sync_unhalt_channel()->halt_reason, reason);
}

static void chan_sync_unhalt_expect_alert(ctest_t *test, uint8_t reason) {
    channels_alert alert;
    memset(&alert, 0, sizeof alert);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 1u);
    CHECK(test, bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, reason);
    CHECK_EQ_U64(test, alert.stopped, 1u);
}

static void chan_sync_unhalt_expect_quiet(ctest_t *test, uint32_t ticks) {
    for (uint32_t index = 0; index < ticks; index++) {
        CHECK(test, bench_tick(0));
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0u);
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0u);
    }
}

static void chan_sync_unhalt_stop(ctest_t *test, uint8_t outcome, uint16_t status, uint8_t reason) {
    uint32_t call = chan_sync_unhalt_next_call(test);
    chan_sync_unhalt_answer(test, call, outcome, status);
    chan_sync_unhalt_expect_alert(test, reason);
    chan_sync_unhalt_expect(test, 1u, reason);
    chan_sync_unhalt_expect_quiet(test, 3u);
}

static void chan_sync_unhalt_fail_to_streak(ctest_t *test) {
    for (uint32_t index = 0; index < 5u; index++) {
        uint32_t call = 0;
        CHECK(test, bench_queue_pub(20u + index, 1u, EDITORIAL_MODE_API));
        call = chan_sync_unhalt_next_call(test);
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0u);
        chan_sync_unhalt_answer(test, call, OUTCALL_OUTCOME_REFUSED, 400u);
    }
    chan_sync_unhalt_expect_alert(test, 3u);
    chan_sync_unhalt_expect(test, 1u, 3u);
}

static void t_chan_sync_unhalt_missing_key_runs_after_switch_on(ctest_t *test) {
    uint32_t call = 0;
    chan_sync_unhalt_open(test);
    CHECK(test, bench_queue_pub(11u, 1u, EDITORIAL_MODE_API));
    chan_sync_unhalt_stop(test, OUTCALL_OUTCOME_NOT_CONFIGURED, 0u, 2u);
    CHECK(test, bench_set_switch(1u, 1u));
    chan_sync_unhalt_expect(test, 0u, 0u);
    call = chan_sync_unhalt_next_call(test);
    chan_sync_unhalt_answer(test, call, OUTCALL_OUTCOME_OK, 200u);
    CHECK_EQ_U64(test, chan_sync_unhalt_queued(), 0u);
    chan_sync_unhalt_expect_quiet(test, 3u);
}

static void t_chan_sync_unhalt_refused_key_keeps_the_post_and_runs_after_switch_on(ctest_t *test) {
    uint32_t call = 0;
    chan_sync_unhalt_open(test);
    CHECK(test, bench_queue_pub(12u, 1u, EDITORIAL_MODE_API));
    chan_sync_unhalt_stop(test, OUTCALL_OUTCOME_UNAUTHORIZED, 401u, 1u);
    CHECK_EQ_U64(test, chan_sync_unhalt_queued(), 1u);
    CHECK(test, bench_set_switch(1u, 1u));
    chan_sync_unhalt_expect(test, 0u, 0u);
    call = chan_sync_unhalt_next_call(test);
    chan_sync_unhalt_answer(test, call, OUTCALL_OUTCOME_OK, 200u);
    CHECK_EQ_U64(test, chan_sync_unhalt_queued(), 0u);
}

static void t_chan_sync_unhalt_repeated_failure_starts_a_new_count(ctest_t *test) {
    chan_sync_unhalt_open(test);
    chan_sync_unhalt_fail_to_streak(test);
    CHECK_EQ_U64(test, chan_sync_unhalt_channel()->fail_streak, 5u);
    CHECK(test, bench_set_switch(1u, 1u));
    chan_sync_unhalt_expect(test, 0u, 0u);
    CHECK_EQ_U64(test, chan_sync_unhalt_channel()->fail_streak, 0u);
    chan_sync_unhalt_fail_to_streak(test);
}

static void t_chan_sync_unhalt_same_cause_stops_again_with_one_alert(ctest_t *test) {
    chan_sync_unhalt_open(test);
    CHECK(test, bench_queue_pub(13u, 1u, EDITORIAL_MODE_API));
    chan_sync_unhalt_stop(test, OUTCALL_OUTCOME_NOT_CONFIGURED, 0u, 2u);
    CHECK(test, bench_set_switch(1u, 1u));
    chan_sync_unhalt_stop(test, OUTCALL_OUTCOME_NOT_CONFIGURED, 0u, 2u);
    CHECK(test, bench_set_switch(1u, 1u));
    chan_sync_unhalt_stop(test, OUTCALL_OUTCOME_UNAUTHORIZED, 401u, 1u);
    CHECK_EQ_U64(test, chan_sync_unhalt_queued(), 1u);
}

static void t_chan_sync_unhalt_nothing_else_clears_the_stop(ctest_t *test) {
    chan_sync_unhalt_open(test);
    CHECK(test, bench_queue_pub(14u, 1u, EDITORIAL_MODE_API));
    chan_sync_unhalt_stop(test, OUTCALL_OUTCOME_NOT_CONFIGURED, 0u, 2u);
    CHECK(test, bench_tick(86400u));
    chan_sync_unhalt_expect(test, 1u, 2u);
    CHECK(test, chan_sync_bench_start(2u));
    chan_sync_unhalt_expect(test, 1u, 2u);
    CHECK(test, bench_set_channel_enabled(1u, 1u));
    chan_sync_unhalt_expect(test, 1u, 2u);
    CHECK(test, bench_add_channel(1u, 1u, EDITORIAL_CLASS_RECORD_ONLY, 0));
    chan_sync_unhalt_expect(test, 1u, 2u);
    CHECK(test, bench_set_switch(1u, 0u));
    chan_sync_unhalt_expect(test, 1u, 2u);
    CHECK(test, bench_queue_pub(15u, 1u, EDITORIAL_MODE_API));
    chan_sync_unhalt_expect_quiet(test, 3u);
    CHECK(test, chan_sync_bench_refold());
    chan_sync_unhalt_expect(test, 1u, 2u);
}

static void t_chan_sync_unhalt_switch_on_asks_for_a_wake(ctest_t *test) {
    chan_sync_unhalt_open(test);
    CHECK(test, bench_queue_pub(16u, 1u, EDITORIAL_MODE_API));
    chan_sync_unhalt_stop(test, OUTCALL_OUTCOME_NOT_CONFIGURED, 0u, 2u);
    CHECK_EQ_U64(test, chan_sync_bench_book()->wake_s, 0u);
    CHECK(test, bench_set_switch(1u, 1u));
    CHECK_EQ_U64(test, chan_sync_bench_book()->wake_s, 1u);
}

static void t_chan_sync_unhalt_keeps_a_rate_limit_wait_and_the_refresh_floor(ctest_t *test) {
    static chan_sync_book start;
    chan_sync_unhalt_open(test);
    start = *chan_sync_bench_book();
    start.channels[0].halted = 1u;
    start.channels[0].halt_reason = 3u;
    start.channels[0].fail_streak = 9u;
    start.channels[0].wait_s = 90u;
    start.channels[0].refresh_used = 1u;
    start.channels[0].refresh_time_set = 1u;
    start.channels[0].last_refresh_utc = BENCH_BASE_TIME_S;
    CHECK(test, chan_sync_bench_preset(&start));
    CHECK(test, bench_set_switch(1u, 1u));
    chan_sync_unhalt_expect(test, 0u, 0u);
    CHECK_EQ_U64(test, chan_sync_unhalt_channel()->wait_s, 90u);
    CHECK_EQ_U64(test, chan_sync_unhalt_channel()->refresh_used, 0u);
    CHECK_EQ_I64(test, chan_sync_unhalt_channel()->last_refresh_utc, BENCH_BASE_TIME_S);
    CHECK(test, !chan_sync_refresh_floor_ok(chan_sync_unhalt_channel(), BENCH_BASE_TIME_S + 599));
    CHECK(test, chan_sync_refresh_floor_ok(chan_sync_unhalt_channel(), BENCH_BASE_TIME_S + 600));
}

CTEST_SUITE("chan_sync_unhalt",
            {"missing_key_runs_after_switch_on", t_chan_sync_unhalt_missing_key_runs_after_switch_on},
            {"refused_key_keeps_the_post_and_runs_after_switch_on",
             t_chan_sync_unhalt_refused_key_keeps_the_post_and_runs_after_switch_on},
            {"repeated_failure_starts_a_new_count", t_chan_sync_unhalt_repeated_failure_starts_a_new_count},
            {"same_cause_stops_again_with_one_alert", t_chan_sync_unhalt_same_cause_stops_again_with_one_alert},
            {"nothing_else_clears_the_stop", t_chan_sync_unhalt_nothing_else_clears_the_stop},
            {"switch_on_asks_for_a_wake", t_chan_sync_unhalt_switch_on_asks_for_a_wake},
            {"keeps_a_rate_limit_wait_and_the_refresh_floor",
             t_chan_sync_unhalt_keeps_a_rate_limit_wait_and_the_refresh_floor})
