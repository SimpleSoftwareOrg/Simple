#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

static outcall_want quota_open_two_step(ctest_t *test) {
    outcall_want want;
    memset(&want, 0, sizeof want);
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(5u, 5u, EDITORIAL_CLASS_LISTING, EDITORIAL_CHAN_TWO_STEP));
    CHECK(test, bench_set_switch(5u, 1u));
    CHECK(test, bench_queue_pub(400u, 5u, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_CHECK);
    return want;
}

static void quota_answer_ok(ctest_t *test, const outcall_want *want, uint32_t used, uint32_t total) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .error_code = used, .expires_in_s = total};
    outcall_done done = bench_make_done(want->call, 5u, CHANNELS_OP_CHECK, OUTCALL_OUTCOME_OK);
    channels_quota_read reading;
    channels_ended ended;
    done.http_status = 200;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_QUOTA_READ, 0, &reading, sizeof reading));
    CHECK_EQ_U64(test, reading.channel, 5u);
    CHECK_EQ_U64(test, reading.used, used);
    CHECK_EQ_U64(test, reading.total, total);
    CHECK(test, reading.read_utc >= (int64_t)BENCH_BASE_TIME_S);
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.remote_id_bytes, 0);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_QUOTA_FAILED), 0);
}

static void quota_answer_single_container(ctest_t *test, const outcall_want *want) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .expires_in_s = 1,
                             .remote_id_bytes = 2, .remote_id = "c1"};
    outcall_done done = bench_make_done(want->call, 5u, CHANNELS_OP_SEND, OUTCALL_OUTCOME_OK);
    done.http_status = 200;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
}

static void quota_answer_live(ctest_t *test, const outcall_want *want) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .remote_id_bytes = 3, .remote_id = "med"};
    outcall_done done = bench_make_done(want->call, 5u, CHANNELS_OP_PUBLISH_STEP, OUTCALL_OUTCOME_OK);
    done.http_status = 200;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
}

static void quota_complete_publication(ctest_t *test) {
    outcall_want want;
    outcall_want quota = quota_open_two_step(test);
    quota_answer_ok(test, &quota, 0u, 100u);
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_SEND);
    quota_answer_single_container(test, &want);
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_PUBLISH_STEP);
    quota_answer_live(test, &want);
}

static void t_chan_quota_full_waits_rereads_and_publishes(ctest_t *test) {
    outcall_want quota = quota_open_two_step(test);
    outcall_want want;
    chan_sync_waiting_info waiting;
    quota_answer_ok(test, &quota, 100u, 100u);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    waiting = chan_sync_waiting(chan_sync_bench_book(), 5u);
    CHECK_EQ_U64(test, waiting.total, 1);
    CHECK_EQ_U64(test, waiting.quota, 1);
    CHECK_EQ_I64(test, waiting.reason, CHAN_WAIT_QUOTA);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 5u)->wait_s, 3600);
    CHECK(test, bench_tick(3599));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_CHECK);
    quota_answer_ok(test, &want, 99u, 100u);
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_SEND);
}

static void t_chan_quota_fresh_reading_is_used_within_hour(ctest_t *test) {
    outcall_want want;
    outcall_want quota = quota_open_two_step(test);
    quota_answer_ok(test, &quota, 0u, 100u);
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_SEND);
    quota_answer_single_container(test, &want);
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_PUBLISH_STEP);
    quota_answer_live(test, &want);
    CHECK(test, bench_queue_pub(401u, 5u, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_SEND);
}

static void t_chan_quota_reading_older_than_hour_is_read_again(ctest_t *test) {
    static outcall_want want;
    quota_complete_publication(test);
    bench_set_time_s((int64_t)BENCH_BASE_TIME_S + 5000);
    CHECK(test, bench_queue_pub(402u, 5u, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_CHECK);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 5u).ready, 0);
}

static void t_chan_quota_limited_read_waits_without_loop(ctest_t *test) {
    outcall_want quota = quota_open_two_step(test);
    outcall_want want;
    outcall_done done = bench_make_done(quota.call, 5u, CHANNELS_OP_CHECK, OUTCALL_OUTCOME_LIMITED);
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED};
    channels_quota_failed failed;
    channels_ended ended;
    done.http_status = 429;
    done.retry_after_s = 120;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_QUOTA_FAILED, 0, &failed, sizeof failed));
    CHECK_EQ_U64(test, failed.channel, 5u);
    CHECK_EQ_U64(test, failed.result, CHANNELS_RESULT_RATE_LIMITED);
    CHECK_EQ_U64(test, failed.wait_s, 360u);
    CHECK_EQ_U64(test, failed.outcall_outcome, OUTCALL_OUTCOME_LIMITED);
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.remote_id_bytes, 0);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 5u)->wait_s, 360);
    CHECK(test, bench_tick(359));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_CHECK);
}

static void t_chan_quota_unauthorized_halts_and_records_failure(ctest_t *test) {
    outcall_want quota = quota_open_two_step(test);
    outcall_done done = bench_make_done(quota.call, 5u, CHANNELS_OP_CHECK, OUTCALL_OUTCOME_UNAUTHORIZED);
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED};
    channels_quota_failed failed;
    channels_alert alert;
    done.http_status = 401;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_QUOTA_FAILED, 0, &failed, sizeof failed));
    CHECK_EQ_U64(test, failed.channel, 5u);
    CHECK_EQ_U64(test, failed.result, CHANNELS_RESULT_AUTH_REFUSED);
    CHECK_EQ_U64(test, failed.wait_s, 0u);
    CHECK_EQ_U64(test, failed.outcall_outcome, OUTCALL_OUTCOME_UNAUTHORIZED);
    CHECK(test, bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, CHANNELS_ALERT_AUTH_EXPIRED);
    CHECK_EQ_U64(test, alert.stopped, 1u);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 5u)->halted, 1u);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 5u)->quota.set, 0u);
}

static void t_quota_answer_is_taken_after_the_service_changed(ctest_t *test) {
    const outcall_want want = quota_open_two_step(test);
    CHECK(test, bench_add_channel(5u, 4u, EDITORIAL_CLASS_LISTING, EDITORIAL_CHAN_TWO_STEP));
    quota_answer_ok(test, &want, 0u, 100u);
    CHECK_EQ_U64(test, chan_sync_bench_book()->channels[4].quota.call, 0u);
}

static void t_a_quota_answer_leaves_the_token_call_of_another_channel_alone(ctest_t *test) {
    channels_done_arg token = {.flags = CHANNELS_DONE_FLAG_EXCHANGED | CHANNELS_DONE_FLAG_CAPTURED, .expires_in_s = 3599u};
    const outcall_want quota = quota_open_two_step(test);
    outcall_want refresh = {0};
    outcall_done done;
    CHECK(test, bench_add_tokenless_channel(3u, CHANNELS_SERVICE_BUSINESS, EDITORIAL_CLASS_LISTING, 0));
    CHECK(test, bench_set_switch(3u, 1u));
    CHECK(test, bench_queue_pub(401u, 3u, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &refresh, sizeof refresh));
    CHECK_EQ_U64(test, refresh.operation, CHANNELS_OP_TOKEN_REFRESH);
    quota_answer_ok(test, &quota, 0u, 100u);
    CHECK(test, chan_sync_refresh_flying(chan_sync_bench_book()));
    done = bench_make_done(refresh.call, CHANNELS_SERVICE_BUSINESS, CHANNELS_OP_TOKEN_REFRESH, OUTCALL_OUTCOME_OK);
    done.http_status = 200;
    done = bench_done_with_arg(&done, &token);
    CHECK(test, bench_answer(&done));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 1u);
    CHECK(test, chan_sync_channel_of(chan_sync_bench_book(), 3u)->token_use_s != 0);
}

CTEST_SUITE("chan_sync_quota",
            {"a_quota_answer_leaves_the_token_call_of_another_channel_alone",
             t_a_quota_answer_leaves_the_token_call_of_another_channel_alone},
            {"answer_is_taken_after_the_service_changed", t_quota_answer_is_taken_after_the_service_changed},
            {"quota_full_waits_rereads_and_publishes", t_chan_quota_full_waits_rereads_and_publishes},
            {"quota_fresh_reading_is_used_within_hour", t_chan_quota_fresh_reading_is_used_within_hour},
            {"quota_reading_older_than_hour_is_read_again", t_chan_quota_reading_older_than_hour_is_read_again},
            {"quota_limited_read_waits_without_loop", t_chan_quota_limited_read_waits_without_loop},
            {"quota_unauthorized_halts_and_records_failure",
             t_chan_quota_unauthorized_halts_and_records_failure})
