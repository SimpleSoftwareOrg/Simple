#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

static outcall_want start_single(ctest_t *test, uint8_t channel, uint8_t cls, uint32_t pub_num) {
    outcall_want want;
    memset(&want, 0, sizeof want);
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(channel, channel, cls, 0));
    CHECK(test, bench_set_switch(channel, 1));
    CHECK(test, bench_queue_pub(pub_num, channel, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    return want;
}

static void t_ok_with_remote_id_ends_live_and_records_last_success(ctest_t *test) {
    outcall_want want = start_single(test, 3, EDITORIAL_CLASS_LISTING, 1);
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .remote_id_bytes = 6, .remote_id = "post99"};
    outcall_done done = bench_make_done(want.call, 3, 1, OUTCALL_OUTCOME_OK);
    channels_ended ended;
    char tail[32];
    bench_tail_buf tail_buf = {.fixed = &ended, .fixed_len = sizeof ended, .tail = tail, .tail_cap = sizeof tail};
    int64_t ok_time = 0;
    done.http_status = 200;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output_tail(CHANNELS_ENDED, 0, &tail_buf));
    CHECK_EQ_U64(test, ended.result, 1);
    CHECK_EQ_U64(test, ended.http_status, 200);
    CHECK_EQ_STR(test, tail, "post99");
    CHECK(test, chan_sync_last_success(chan_sync_bench_book(), 3, &ok_time));
    CHECK_EQ_I64(test, ok_time, BENCH_BASE_TIME_S + 1);
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 3) == NULL);
}

static void t_not_sent_transport_failure_is_retryable_with_backoff(ctest_t *test) {
    outcall_want want = start_single(test, 1, EDITORIAL_CLASS_RECORD_ONLY, 2);
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_NOT_SENT};
    outcall_done done = bench_make_done(want.call, 1, 1, OUTCALL_OUTCOME_UNREACHABLE);
    channels_ended ended;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, 2);
    CHECK_EQ_U64(test, ended.retryable, 1);
    CHECK_EQ_U64(test, ended.wait_s, 60);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, bench_tick(58));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

static void t_exchanged_timeout_and_5xx_become_unknown(ctest_t *test) {
    outcall_want want = start_single(test, 3, EDITORIAL_CLASS_LISTING, 3);
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED};
    outcall_done done = bench_make_done(want.call, 3, 1, OUTCALL_OUTCOME_TIMEOUT);
    channels_ended ended;
    channels_check_wanted wanted;
    done.http_status = 503;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, 7);
    CHECK_EQ_U64(test, ended.retryable, 0);
    CHECK_EQ_U64(test, ended.reason, 3);
    CHECK(test, bench_find_output(CHANNELS_CHECK_WANTED, 0, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, wanted.check_number, 1);
    CHECK_EQ_U64(test, wanted.wait_s, 60);
}

static void t_rate_limit_waits_far_side_time_bounded_to_3600(ctest_t *test) {
    outcall_want want = start_single(test, 1, EDITORIAL_CLASS_RECORD_ONLY, 4);
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED};
    outcall_done done = bench_make_done(want.call, 1, 1, OUTCALL_OUTCOME_LIMITED);
    channels_ended ended;
    done.http_status = 429;
    done.retry_after_s = 120;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, 3);
    CHECK_EQ_U64(test, ended.retryable, 0);
    CHECK_EQ_U64(test, ended.wait_s, 360);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).rate_limited, 1);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, bench_tick(359));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

static void t_queue_full_stays_due_without_counting_as_failure(ctest_t *test) {
    outcall_want want = start_single(test, 1, EDITORIAL_CLASS_RECORD_ONLY, 5);
    outcall_done done = bench_make_done(want.call, 1, 1, OUTCALL_OUTCOME_LIMITED);
    channels_ended ended;
    chan_sync_failure fail;
    done.attempts = 0;
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, 4);
    CHECK_EQ_U64(test, ended.retryable, 1);
    CHECK_EQ_U64(test, ended.wait_s, 5);
    CHECK(test, !chan_sync_last_failure(chan_sync_bench_book(), 1, &fail));
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 1);
}

static void t_content_refused_and_too_large_never_repeat(ctest_t *test) {
    outcall_want want = start_single(test, 1, EDITORIAL_CLASS_RECORD_ONLY, 6);
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED};
    outcall_done done = bench_make_done(want.call, 1, 1, OUTCALL_OUTCOME_REFUSED);
    channels_ended ended;
    done.http_status = 422;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, 5);
    CHECK_EQ_U64(test, ended.retryable, 0);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 0);
}

static bool open_auth_channel(uint8_t channel, uint32_t first_pub, uint32_t second_pub) {
    bool ready = bench_add_channel(channel, channel, EDITORIAL_CLASS_RECORD_ONLY, 0);
    ready = ready && bench_set_switch(channel, 1);
    ready = ready && bench_queue_pub(first_pub, channel, EDITORIAL_MODE_API);
    if (second_pub != 0) ready = ready && bench_queue_pub(second_pub, channel, EDITORIAL_MODE_API);
    return ready;
}

static void setup_auth_two_channels(ctest_t *test, outcall_want *first, outcall_want *second) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, open_auth_channel(1, 10, 11));
    CHECK(test, open_auth_channel(2, 20, 0));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, first, sizeof *first));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 1, second, sizeof *second));
}

static void t_unauthorized_halts_only_that_channel_and_alerts(ctest_t *test) {
    outcall_want want;
    outcall_want other_want;
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED};
    outcall_done done;
    channels_alert alert;
    setup_auth_two_channels(test, &want, &other_want);
    done = bench_make_done(want.call, 1, 1, OUTCALL_OUTCOME_UNAUTHORIZED);
    done.http_status = 401;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, 1);
    CHECK_EQ_U64(test, alert.stopped, 1);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).halted, 2);
    done = bench_make_done(other_want.call, 2, 1, OUTCALL_OUTCOME_OK);
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 2)->halted, 0);
}

static void t_five_consecutive_failures_stop_channel_and_alert(ctest_t *test) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED};
    channels_alert alert;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(1, 1, EDITORIAL_CLASS_RECORD_ONLY, 0));
    CHECK(test, bench_set_switch(1, 1));
    for (uint32_t round = 1; round <= 5; round++) {
        outcall_want want;
        outcall_done done;
        CHECK(test, bench_queue_pub(100 + round, 1, EDITORIAL_MODE_API));
        CHECK(test, bench_tick(0));
        CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
        done = bench_make_done(want.call, 1, 1, OUTCALL_OUTCOME_REFUSED);
        done.http_status = 400;
        done = bench_done_with_arg(&done, &arg);
        CHECK(test, bench_answer(&done));
    }
    CHECK(test, bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, 3);
    CHECK_EQ_U64(test, alert.failure_count, 5);
    CHECK_EQ_U64(test, alert.stopped, 1);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 1)->halted, 1);
}

static void t_not_configured_halts_channel_and_keeps_due_item(ctest_t *test) {
    outcall_want want = start_single(test, 1, EDITORIAL_CLASS_RECORD_ONLY, 9);
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_NOT_SENT};
    outcall_done done = bench_make_done(want.call, 1, 1, OUTCALL_OUTCOME_NOT_CONFIGURED);
    channels_alert alert;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, 2);
    CHECK_EQ_U64(test, alert.stopped, 1);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).halted, 1);
}

static void t_bad_answer_and_lost_become_unknown(ctest_t *test) {
    outcall_want want = start_single(test, 3, EDITORIAL_CLASS_LISTING, 12);
    outcall_done done = bench_make_done(want.call, 3, 1, OUTCALL_OUTCOME_BAD_ANSWER);
    channels_ended ended;
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, 7);
    CHECK_EQ_U64(test, ended.reason, 4);
    want = start_single(test, 3, EDITORIAL_CLASS_LISTING, 13);
    done = bench_make_done(want.call, 3, 1, OUTCALL_OUTCOME_LOST);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, 7);
    CHECK_EQ_U64(test, ended.reason, 2);
}

CTEST_SUITE("chan_sync_outcome",
            {"ok_with_remote_id_ends_live_and_records_last_success",
             t_ok_with_remote_id_ends_live_and_records_last_success},
            {"not_sent_transport_failure_is_retryable_with_backoff",
             t_not_sent_transport_failure_is_retryable_with_backoff},
            {"exchanged_timeout_and_5xx_become_unknown", t_exchanged_timeout_and_5xx_become_unknown},
            {"rate_limit_waits_far_side_time_bounded_to_3600", t_rate_limit_waits_far_side_time_bounded_to_3600},
            {"queue_full_stays_due_without_counting_as_failure", t_queue_full_stays_due_without_counting_as_failure},
            {"content_refused_and_too_large_never_repeat", t_content_refused_and_too_large_never_repeat},
            {"unauthorized_halts_only_that_channel_and_alerts", t_unauthorized_halts_only_that_channel_and_alerts},
            {"five_consecutive_failures_stop_channel_and_alert", t_five_consecutive_failures_stop_channel_and_alert},
            {"not_configured_halts_channel_and_keeps_due_item", t_not_configured_halts_channel_and_keeps_due_item},
            {"bad_answer_and_lost_become_unknown", t_bad_answer_and_lost_become_unknown})
