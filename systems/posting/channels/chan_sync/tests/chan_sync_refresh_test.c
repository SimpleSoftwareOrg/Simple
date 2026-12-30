#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

typedef struct chan_sync_refresh_case {
    uint8_t channel;
    uint8_t outcome_class;
    uint8_t reserved[2];
    uint32_t first_pub;
    uint32_t second_pub;
} chan_sync_refresh_case;

typedef struct chan_sync_refresh_reply {
    uint16_t status;
    uint8_t service;
    uint8_t outcome;
    uint8_t captured;
    uint8_t reserved[3];
} chan_sync_refresh_reply;

static outcall_want chan_sync_refresh_open_send(ctest_t *test, const chan_sync_refresh_case *spec) {
    outcall_want want;
    memset(&want, 0, sizeof want);
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(spec->channel, spec->channel, spec->outcome_class, 0));
    CHECK(test, bench_set_switch(spec->channel, 1));
    CHECK(test, bench_queue_pub(spec->first_pub, spec->channel, EDITORIAL_MODE_API));
    if (spec->second_pub != 0) CHECK(test, bench_queue_pub(spec->second_pub, spec->channel, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    return want;
}

static bool chan_sync_refresh_answer_unauthorized(const outcall_want *want, uint8_t service) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED | CHANNELS_DONE_FLAG_REFRESH};
    outcall_done done = bench_make_done(want->call, service, (uint16_t)want->operation, OUTCALL_OUTCOME_UNAUTHORIZED);
    done.http_status = 401;
    done = bench_done_with_arg(&done, &arg);
    return bench_answer(&done);
}

static outcall_want chan_sync_refresh_find_refresh(ctest_t *test, uint8_t channel, uint8_t service) {
    outcall_want want;
    channels_call_arg arg;
    memset(&want, 0, sizeof want);
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_TOKEN_REFRESH);
    CHECK_EQ_U64(test, want.service, service);
    memcpy(&arg, want.arg, sizeof arg);
    CHECK_EQ_U64(test, arg.channel, channel);
    return want;
}

static bool chan_sync_refresh_answer_refresh(const outcall_want *refresh_want, const chan_sync_refresh_reply *reply) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED};
    outcall_done done = bench_make_done(refresh_want->call, reply->service, CHANNELS_OP_TOKEN_REFRESH, reply->outcome);
    if (reply->captured != 0) arg.flags |= CHANNELS_DONE_FLAG_CAPTURED;
    done.http_status = reply->status;
    done = bench_done_with_arg(&done, &arg);
    return bench_answer(&done);
}

static void chan_sync_refresh_start_flow(ctest_t *test, const chan_sync_refresh_case *spec,
                                         outcall_want *send_want, outcall_want *refresh_want) {
    *send_want = chan_sync_refresh_open_send(test, spec);
    CHECK(test, chan_sync_refresh_answer_unauthorized(send_want, spec->channel));
    CHECK(test, bench_tick(0));
    *refresh_want = chan_sync_refresh_find_refresh(test, spec->channel, spec->channel);
}

static void chan_sync_refresh_expect_halted(ctest_t *test, uint8_t channel, uint8_t used, uint8_t pending) {
    const chan_sync_channel *chan = chan_sync_channel_of(chan_sync_bench_book(), channel);
    CHECK(test, chan != NULL);
    CHECK_EQ_U64(test, chan->halted, 1);
    CHECK_EQ_U64(test, chan->refresh_used, used);
    CHECK_EQ_U64(test, chan->refresh_pending, pending);
}

static void chan_sync_refresh_expect_resumed(ctest_t *test, uint8_t channel, uint8_t used) {
    const chan_sync_channel *chan = chan_sync_channel_of(chan_sync_bench_book(), channel);
    CHECK(test, chan != NULL);
    CHECK_EQ_U64(test, chan->halted, 0);
    CHECK_EQ_U64(test, chan->refresh_used, used);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0);
}

static void chan_sync_refresh_expect_alert(ctest_t *test, uint8_t channel) {
    channels_alert alert;
    CHECK(test, bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.channel, channel);
    CHECK_EQ_U64(test, alert.reason, CHANNELS_ALERT_AUTH_EXPIRED);
    CHECK_EQ_U64(test, alert.stopped, 1);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 1);
}

static void chan_sync_refresh_expect_ended(ctest_t *test, uint8_t result, uint8_t reason) {
    channels_ended ended;
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, result);
    CHECK_EQ_U64(test, ended.reason, reason);
}

static outcall_want chan_sync_refresh_capture_next(ctest_t *test, const chan_sync_refresh_case *spec,
                                                    outcall_want *send_want) {
    outcall_want refresh_want;
    outcall_want next_want;
    chan_sync_refresh_reply reply = {.status = 200u, .service = spec->channel, .outcome = OUTCALL_OUTCOME_OK,
                                     .captured = 1u};
    chan_sync_refresh_start_flow(test, spec, send_want, &refresh_want);
    CHECK(test, chan_sync_refresh_answer_refresh(&refresh_want, &reply));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &next_want, sizeof next_want));
    return next_want;
}

static void t_chan_sync_refresh_unauthorized_requests_one_refresh(ctest_t *test) {
    chan_sync_refresh_case spec = {.channel = 3u, .outcome_class = EDITORIAL_CLASS_LISTING,
                                   .first_pub = 10u, .second_pub = 11u};
    outcall_want send_want = chan_sync_refresh_open_send(test, &spec);
    outcall_want refresh_want;
    channels_started started;
    CHECK(test, chan_sync_refresh_answer_unauthorized(&send_want, 3u));
    chan_sync_refresh_expect_ended(test, CHANNELS_RESULT_UNKNOWN, CHANNELS_UNKNOWN_BAD_ANSWER);
    chan_sync_refresh_expect_halted(test, 3u, 0u, 1u);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0);
    CHECK(test, bench_tick(0));
    refresh_want = chan_sync_refresh_find_refresh(test, 3u, 3u);
    CHECK(test, bench_find_output(CHANNELS_STARTED, 0, &started, sizeof started));
    CHECK_EQ_U64(test, started.operation, 5);
    CHECK_EQ_U64(test, started.channel, 3);
    CHECK_EQ_U64(test, started.service, 3);
    chan_sync_refresh_expect_halted(test, 3u, 1u, 0u);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    (void)refresh_want;
}

static void t_chan_sync_refresh_captured_resumes_and_sends_waiting_due(ctest_t *test) {
    chan_sync_refresh_case spec = {.channel = 3u, .outcome_class = EDITORIAL_CLASS_LISTING,
                                   .first_pub = 20u, .second_pub = 21u};
    outcall_want send_want;
    outcall_want refresh_want;
    static outcall_want next_want;
    chan_sync_refresh_reply reply = {.status = 200u, .service = 3u, .outcome = OUTCALL_OUTCOME_OK, .captured = 1u};
    channels_call_arg next_arg;
    uint8_t second_id[CHANNELS_ID_BYTES];
    chan_sync_refresh_start_flow(test, &spec, &send_want, &refresh_want);
    CHECK(test, chan_sync_refresh_answer_refresh(&refresh_want, &reply));
    chan_sync_refresh_expect_ended(test, CHANNELS_RESULT_REFRESHED, 0u);
    chan_sync_refresh_expect_resumed(test, 3u, 1u);
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &next_want, sizeof next_want));
    CHECK_EQ_U64(test, next_want.operation, CHANNELS_OP_SEND);
    CHECK_EQ_U64(test, next_want.service, 3);
    memcpy(&next_arg, next_want.arg, sizeof next_arg);
    bench_make_id(second_id, 21u);
    CHECK_EQ_MEM(test, next_arg.pub_id, 16, second_id, 16);
}

static void chan_sync_refresh_check_failure(ctest_t *test, const chan_sync_refresh_case *spec,
                                            const chan_sync_refresh_reply *reply) {
    outcall_want send_want;
    outcall_want refresh_want;
    chan_sync_refresh_start_flow(test, spec, &send_want, &refresh_want);
    CHECK(test, chan_sync_refresh_answer_refresh(&refresh_want, reply));
    chan_sync_refresh_expect_alert(test, spec->channel);
    chan_sync_refresh_expect_halted(test, spec->channel, 1u, 0u);
    CHECK(test, bench_tick(60));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void t_chan_sync_refresh_failed_answer_stays_halted_with_one_alert(ctest_t *test) {
    chan_sync_refresh_case spec = {.channel = 1u, .outcome_class = EDITORIAL_CLASS_RECORD_ONLY, .first_pub = 30u};
    chan_sync_refresh_reply not_captured = {.status = 200u, .service = 1u, .outcome = OUTCALL_OUTCOME_OK};
    chan_sync_refresh_check_failure(test, &spec, &not_captured);
    chan_sync_refresh_reply bad_status = {.status = 400u, .service = 1u, .outcome = OUTCALL_OUTCOME_UNAUTHORIZED};
    chan_sync_refresh_check_failure(test, &spec, &bad_status);
}

static void t_chan_sync_refresh_bad_answer_and_timeout_stay_halted(ctest_t *test) {
    chan_sync_refresh_case spec = {.channel = 1u, .outcome_class = EDITORIAL_CLASS_RECORD_ONLY, .first_pub = 31u};
    chan_sync_refresh_reply bad_answer = {.status = 0u, .service = 1u, .outcome = OUTCALL_OUTCOME_BAD_ANSWER};
    chan_sync_refresh_check_failure(test, &spec, &bad_answer);
    chan_sync_refresh_reply timeout = {.status = 0u, .service = 1u, .outcome = OUTCALL_OUTCOME_TIMEOUT};
    chan_sync_refresh_check_failure(test, &spec, &timeout);
}

static void t_chan_sync_refresh_second_unauthorized_needs_person(ctest_t *test) {
    chan_sync_refresh_case spec = {.channel = 3u, .outcome_class = EDITORIAL_CLASS_LISTING,
                                   .first_pub = 40u, .second_pub = 41u};
    outcall_want send_want;
    outcall_want next_want = chan_sync_refresh_capture_next(test, &spec, &send_want);
    CHECK_EQ_U64(test, next_want.operation, CHANNELS_OP_SEND);
    CHECK(test, chan_sync_refresh_answer_unauthorized(&next_want, 3u));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    chan_sync_refresh_expect_alert(test, 3u);
    chan_sync_refresh_expect_halted(test, 3u, 1u, 0u);
}

static void t_chan_sync_refresh_person_switch_rearms(ctest_t *test) {
    chan_sync_refresh_case spec = {.channel = 2u, .outcome_class = EDITORIAL_CLASS_LISTING,
                                   .first_pub = 42u, .second_pub = 43u};
    outcall_want send_want;
    outcall_want next_want = chan_sync_refresh_capture_next(test, &spec, &send_want);
    outcall_want third_want;
    CHECK(test, chan_sync_refresh_answer_unauthorized(&next_want, 2u));
    chan_sync_refresh_expect_alert(test, 2u);
    chan_sync_refresh_expect_halted(test, 2u, 1u, 0u);
    CHECK(test, bench_set_switch(2u, 1u));
    bench_set_time_s(BENCH_BASE_TIME_S + 700);
    CHECK(test, bench_queue_pub(44u, 2u, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &third_want, sizeof third_want));
    CHECK_EQ_U64(test, third_want.operation, CHANNELS_OP_SEND);
    CHECK(test, chan_sync_refresh_answer_unauthorized(&third_want, 2u));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, bench_tick(0));
    (void)chan_sync_refresh_find_refresh(test, 2u, 2u);
}

static void chan_sync_refresh_capture_for_record_only(ctest_t *test, outcall_want *next_want) {
    chan_sync_refresh_case spec = {.channel = 1u, .outcome_class = EDITORIAL_CLASS_RECORD_ONLY,
                                   .first_pub = 50u, .second_pub = 51u};
    outcall_want send_want = chan_sync_refresh_capture_next(test, &spec, &send_want);
    *next_want = send_want;
}

static void t_chan_sync_refresh_send_may_have_posted_is_never_resent(ctest_t *test) {
    outcall_want next_want;
    channels_call_arg next_arg;
    uint8_t first_id[CHANNELS_ID_BYTES];
    uint8_t second_id[CHANNELS_ID_BYTES];
    chan_sync_refresh_capture_for_record_only(test, &next_want);
    CHECK_EQ_U64(test, next_want.operation, CHANNELS_OP_SEND);
    memcpy(&next_arg, next_want.arg, sizeof next_arg);
    bench_make_id(first_id, 50u);
    bench_make_id(second_id, 51u);
    CHECK(test, memcmp(next_arg.pub_id, first_id, 16) != 0);
    CHECK_EQ_MEM(test, next_arg.pub_id, 16, second_id, 16);
    CHECK(test, bench_tick(60));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void chan_sync_refresh_pair_channels(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(1u, 1u, EDITORIAL_CLASS_RECORD_ONLY, 0));
    CHECK(test, bench_add_channel(2u, 2u, EDITORIAL_CLASS_RECORD_ONLY, 0));
    CHECK(test, bench_set_switch(1u, 1));
    CHECK(test, bench_set_switch(2u, 1));
}

static void chan_sync_refresh_pair_open(ctest_t *test, outcall_want *first, outcall_want *second) {
    chan_sync_refresh_pair_channels(test);
    CHECK(test, bench_queue_pub(60u, 1u, EDITORIAL_MODE_API));
    CHECK(test, bench_queue_pub(61u, 2u, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, first, sizeof *first));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 1, second, sizeof *second));
}

static void chan_sync_refresh_pair_answer_second(ctest_t *test, const outcall_want *second) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED};
    outcall_done done = bench_make_done(second->call, 2u, 1u, OUTCALL_OUTCOME_OK);
    done.http_status = 200;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 2)->halted, 0);
    CHECK(test, chan_sync_last_success(chan_sync_bench_book(), 2u, NULL));
}

static void t_chan_sync_refresh_two_channels_are_independent(ctest_t *test) {
    outcall_want first;
    outcall_want second;
    chan_sync_refresh_pair_open(test, &first, &second);
    CHECK(test, chan_sync_refresh_answer_unauthorized(&first, 1u));
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 1)->halted, 1);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 2)->halted, 0);
    chan_sync_refresh_pair_answer_second(test, &second);
}

static void t_chan_sync_refresh_restart_in_middle_keeps_halt(ctest_t *test) {
    chan_sync_refresh_case spec = {.channel = 1u, .outcome_class = EDITORIAL_CLASS_RECORD_ONLY,
                                   .first_pub = 70u, .second_pub = 71u};
    outcall_want send_want;
    outcall_want refresh_want;
    chan_sync_refresh_start_flow(test, &spec, &send_want, &refresh_want);
    CHECK(test, bench_leaves(1u));
    CHECK(test, chan_sync_bench_start(2));
    chan_sync_refresh_expect_alert(test, 1u);
    chan_sync_refresh_expect_halted(test, 1u, 1u, 0u);
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1u) == NULL);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static outcall_want chan_sync_refresh_open_listing_send(ctest_t *test, uint32_t pub_num) {
    outcall_want send_want;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(2u, 2u, EDITORIAL_CLASS_LISTING, 0));
    CHECK(test, bench_set_switch(2u, 1));
    CHECK(test, bench_queue_pub(pub_num, 2u, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &send_want, sizeof send_want));
    return send_want;
}

static outcall_want chan_sync_refresh_reach_check(ctest_t *test, uint32_t pub_num) {
    outcall_want send_want = chan_sync_refresh_open_listing_send(test, pub_num);
    outcall_want check_want;
    CHECK(test, bench_leaves(2u));
    CHECK(test, chan_sync_bench_start(2));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_tick(59));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &check_want, sizeof check_want));
    CHECK_EQ_U64(test, check_want.operation, CHANNELS_OP_CHECK);
    (void)send_want;
    return check_want;
}

static void t_chan_sync_refresh_check_unauthorized_requests_refresh(ctest_t *test) {
    outcall_want check_want = chan_sync_refresh_reach_check(test, 80u);
    outcall_want refresh_want;
    CHECK(test, chan_sync_refresh_answer_unauthorized(&check_want, 2u));
    CHECK(test, bench_tick(0));
    refresh_want = chan_sync_refresh_find_refresh(test, 2u, 2u);
    (void)refresh_want;
}

static void t_chan_sync_refresh_check_resumes_and_rechecks(ctest_t *test) {
    outcall_want check_want = chan_sync_refresh_reach_check(test, 81u);
    outcall_want refresh_want;
    static outcall_want again_want;
    chan_sync_refresh_reply reply = {.status = 200u, .service = 2u, .outcome = OUTCALL_OUTCOME_OK, .captured = 1u};
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .check_verdict = CHANNELS_CHECK_ABSENT};
    channels_check_result result;
    outcall_done done;
    CHECK(test, chan_sync_refresh_answer_unauthorized(&check_want, 2u));
    CHECK(test, bench_tick(0));
    refresh_want = chan_sync_refresh_find_refresh(test, 2u, 2u);
    CHECK(test, chan_sync_refresh_answer_refresh(&refresh_want, &reply));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &again_want, sizeof again_want));
    CHECK_EQ_U64(test, again_want.operation, CHANNELS_OP_CHECK);
    done = bench_make_done(again_want.call, 2u, CHANNELS_OP_CHECK, OUTCALL_OUTCOME_OK);
    done.http_status = 200;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_CHECK_RESULT, 0, &result, sizeof result));
    CHECK_EQ_U64(test, result.verdict, CHANNELS_CHECK_ABSENT);
}

static bool chan_sync_refresh_answer_live(const outcall_want *want, uint8_t service) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .remote_id_bytes = 5, .remote_id = "live1"};
    outcall_done done = bench_make_done(want->call, service, CHANNELS_OP_SEND, OUTCALL_OUTCOME_OK);
    done.http_status = 200;
    done = bench_done_with_arg(&done, &arg);
    return bench_answer(&done);
}

static void chan_sync_refresh_first_cycle_live(ctest_t *test) {
    chan_sync_refresh_case spec = {.channel = 1u, .outcome_class = EDITORIAL_CLASS_RECORD_ONLY,
                                   .first_pub = 100u, .second_pub = 101u};
    outcall_want send_want;
    outcall_want next_want = chan_sync_refresh_capture_next(test, &spec, &send_want);
    CHECK(test, chan_sync_refresh_answer_live(&next_want, 1u));
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 1u)->refresh_used, 0);
    CHECK(test, bench_tick(3600));
    CHECK(test, bench_queue_pub(102u, 1u, EDITORIAL_MODE_API));
    CHECK(test, bench_queue_pub(103u, 1u, EDITORIAL_MODE_API));
}

static void chan_sync_refresh_second_cycle_refresh(ctest_t *test) {
    outcall_want third_want;
    outcall_want refresh_want;
    outcall_want send_want;
    chan_sync_refresh_reply reply = {.status = 200u, .service = 1u, .outcome = OUTCALL_OUTCOME_OK,
                                     .captured = 1u};
    channels_call_arg arg;
    uint8_t pub_id[CHANNELS_ID_BYTES];
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &third_want, sizeof third_want));
    CHECK(test, chan_sync_refresh_answer_unauthorized(&third_want, 1u));
    CHECK(test, bench_tick(0));
    refresh_want = chan_sync_refresh_find_refresh(test, 1u, 1u);
    CHECK(test, chan_sync_refresh_answer_refresh(&refresh_want, &reply));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &send_want, sizeof send_want));
    memcpy(&arg, send_want.arg, sizeof arg);
    bench_make_id(pub_id, 103u);
    CHECK_EQ_U64(test, send_want.operation, CHANNELS_OP_SEND);
    CHECK_EQ_MEM(test, arg.pub_id, 16, pub_id, 16);
}

static void t_chan_sync_refresh_second_expiry_after_floor_refreshes(ctest_t *test) {
    chan_sync_refresh_first_cycle_live(test);
    chan_sync_refresh_second_cycle_refresh(test);
}

static void t_chan_sync_refresh_floor_blocks_alternating_far_side(ctest_t *test) {
    chan_sync_refresh_case spec = {.channel = 1u, .outcome_class = EDITORIAL_CLASS_RECORD_ONLY,
                                   .first_pub = 110u, .second_pub = 111u};
    outcall_want send_want;
    outcall_want next_want = chan_sync_refresh_capture_next(test, &spec, &send_want);
    outcall_want third_want;
    CHECK(test, chan_sync_refresh_answer_live(&next_want, 1u));
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 1u)->refresh_used, 0);
    CHECK(test, bench_queue_pub(112u, 1u, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &third_want, sizeof third_want));
    CHECK(test, chan_sync_refresh_answer_unauthorized(&third_want, 1u));
    chan_sync_refresh_expect_alert(test, 1u);
    chan_sync_refresh_expect_halted(test, 1u, 0u, 0u);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void t_chan_sync_refresh_restart_after_capture_keeps_state(ctest_t *test) {
    chan_sync_refresh_case spec = {.channel = 1u, .outcome_class = EDITORIAL_CLASS_RECORD_ONLY,
                                   .first_pub = 120u};
    outcall_want send_want;
    outcall_want refresh_want;
    outcall_want next_want;
    chan_sync_refresh_reply reply = {.status = 200u, .service = 1u, .outcome = OUTCALL_OUTCOME_OK,
                                     .captured = 1u};
    chan_sync_refresh_start_flow(test, &spec, &send_want, &refresh_want);
    CHECK(test, chan_sync_refresh_answer_refresh(&refresh_want, &reply));
    chan_sync_refresh_expect_resumed(test, 1u, 1u);
    CHECK(test, chan_sync_bench_start(2));
    chan_sync_refresh_expect_resumed(test, 1u, 1u);
    CHECK(test, bench_queue_pub(121u, 1u, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &next_want, sizeof next_want));
    CHECK(test, chan_sync_refresh_answer_unauthorized(&next_want, 1u));
    chan_sync_refresh_expect_alert(test, 1u);
    chan_sync_refresh_expect_halted(test, 1u, 1u, 0u);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void t_chan_sync_refresh_content_refusal_rearms(ctest_t *test) {
    chan_sync_refresh_case spec = {.channel = 1u, .outcome_class = EDITORIAL_CLASS_RECORD_ONLY,
                                   .first_pub = 130u, .second_pub = 131u};
    outcall_want send_want;
    outcall_want next_want = chan_sync_refresh_capture_next(test, &spec, &send_want);
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED};
    outcall_done done = bench_make_done(next_want.call, 1u, CHANNELS_OP_SEND, OUTCALL_OUTCOME_REFUSED);
    done.http_status = 404;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 1u)->refresh_used, 0);
}

static void chan_sync_refresh_replay_flow(ctest_t *test) {
    chan_sync_refresh_case spec = {.channel = 3u, .outcome_class = EDITORIAL_CLASS_LISTING,
                                   .first_pub = 90u, .second_pub = 91u};
    outcall_want send_want;
    outcall_want next_want = chan_sync_refresh_capture_next(test, &spec, &send_want);
    channels_done_arg ok_arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .remote_id_bytes = 5, .remote_id = "live1"};
    outcall_done done = bench_make_done(next_want.call, 3u, CHANNELS_OP_SEND, OUTCALL_OUTCOME_OK);
    done.http_status = 200;
    done = bench_done_with_arg(&done, &ok_arg);
    CHECK(test, bench_answer(&done));
}

static void t_chan_sync_refresh_replay_gives_same_book(ctest_t *test) {
    static chan_sync_book before;
    chan_sync_refresh_replay_flow(test);
    before = *chan_sync_bench_book();
    CHECK(test, chan_sync_bench_refold());
    CHECK_EQ_I64(test, memcmp(&before, chan_sync_bench_book(), sizeof before), 0);
    CHECK(test, chan_sync_bench_refold());
    CHECK_EQ_I64(test, memcmp(&before, chan_sync_bench_book(), sizeof before), 0);
}

CTEST_SUITE("chan_sync_refresh",
            {"unauthorized_requests_one_refresh", t_chan_sync_refresh_unauthorized_requests_one_refresh},
            {"captured_resumes_and_sends_waiting_due", t_chan_sync_refresh_captured_resumes_and_sends_waiting_due},
            {"failed_answer_stays_halted_with_one_alert",
             t_chan_sync_refresh_failed_answer_stays_halted_with_one_alert},
            {"bad_answer_and_timeout_stay_halted", t_chan_sync_refresh_bad_answer_and_timeout_stay_halted},
            {"second_unauthorized_needs_person", t_chan_sync_refresh_second_unauthorized_needs_person},
            {"person_switch_rearms", t_chan_sync_refresh_person_switch_rearms},
            {"send_may_have_posted_is_never_resent", t_chan_sync_refresh_send_may_have_posted_is_never_resent},
            {"two_channels_are_independent", t_chan_sync_refresh_two_channels_are_independent},
            {"restart_in_middle_keeps_halt", t_chan_sync_refresh_restart_in_middle_keeps_halt},
            {"check_unauthorized_requests_refresh", t_chan_sync_refresh_check_unauthorized_requests_refresh},
            {"check_resumes_and_rechecks", t_chan_sync_refresh_check_resumes_and_rechecks},
            {"second_expiry_after_floor_refreshes", t_chan_sync_refresh_second_expiry_after_floor_refreshes},
            {"floor_blocks_alternating_far_side", t_chan_sync_refresh_floor_blocks_alternating_far_side},
            {"restart_after_capture_keeps_state", t_chan_sync_refresh_restart_after_capture_keeps_state},
            {"content_refusal_rearms", t_chan_sync_refresh_content_refusal_rearms},
            {"replay_gives_same_book", t_chan_sync_refresh_replay_gives_same_book})
