#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

typedef struct chan_sync_gosweep_spec {
    uint8_t channel;
    uint8_t reserved[3];
    uint32_t pub_number;
    uint32_t call;
    uint16_t service;
    uint16_t operation;
} chan_sync_gosweep_spec;

typedef struct chan_sync_gosweep_reply {
    uint16_t http_status;
    uint8_t outcome;
    uint8_t flags;
    uint8_t attempts;
} chan_sync_gosweep_reply;

static outcall_go chan_sync_gosweep_make_go(const chan_sync_gosweep_spec *spec) {
    outcall_go event;
    channels_call_arg arg;
    memset(&event, 0, sizeof event);
    memset(&arg, 0, sizeof arg);
    bench_make_id(arg.pub_id, spec->pub_number);
    arg.revision = 1;
    arg.attempt = 1;
    arg.channel = spec->channel;
    arg.step = CHANNELS_STEP_SINGLE;
    event.starts = 1;
    event.call = spec->call;
    event.service = spec->service;
    event.operation = spec->operation;
    event.budget_ms = 10000;
    event.attempt = 1;
    memcpy(event.arg, &arg, sizeof arg);
    return event;
}

static bool chan_sync_gosweep_step_go(const outcall_go *event) {
    return chan_sync_bench_step(CHANNELS_OUTCALL_GO, event, sizeof *event);
}

static bool chan_sync_gosweep_queue(ctest_t *test, uint8_t channel, uint32_t pub_number) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(channel, channel, EDITORIAL_CLASS_RECORD_ONLY, 0));
    CHECK(test, bench_set_switch(channel, 1));
    return bench_queue_pub(pub_number, channel, EDITORIAL_MODE_API);
}

static void chan_sync_gosweep_expect_next_goes(ctest_t *test, uint8_t channel) {
    outcall_want want;
    CHECK(test, bench_tick(0));
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), channel) != NULL);
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.service, channel);
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_SEND);
}

static void chan_sync_gosweep_expect_go_ignored(ctest_t *test, const outcall_go *event) {
    CHECK(test, chan_sync_gosweep_queue(test, 1, 10));
    CHECK(test, chan_sync_gosweep_step_go(event));
    CHECK_EQ_U64(test, chan_sync_bench_out_count(), 0);
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) == NULL);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 1);
    chan_sync_gosweep_expect_next_goes(test, 1);
}

static void chan_sync_gosweep_answer_started(ctest_t *test, uint8_t channel, uint32_t pub_number,
                                             const chan_sync_gosweep_reply *reply) {
    outcall_want want;
    channels_done_arg arg = {.flags = reply->flags};
    outcall_done done;
    memset(&want, 0, sizeof want);
    CHECK(test, chan_sync_gosweep_queue(test, channel, pub_number));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), channel) != NULL);
    done = bench_make_done(want.call, channel, want.operation, reply->outcome);
    done.http_status = reply->http_status;
    done.attempts = reply->attempts;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), channel) == NULL);
}

static void chan_sync_gosweep_start_refresh(ctest_t *test, uint32_t pub_number) {
    outcall_want want;
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED | CHANNELS_DONE_FLAG_REFRESH};
    outcall_done done;
    memset(&want, 0, sizeof want);
    CHECK(test, chan_sync_gosweep_queue(test, 1, pub_number));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    done = bench_make_done(want.call, 1, CHANNELS_OP_SEND, OUTCALL_OUTCOME_UNAUTHORIZED);
    done.http_status = 401;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
}

static void chan_sync_gosweep_answer_refresh(ctest_t *test, uint8_t outcome, uint8_t flags) {
    outcall_want want;
    channels_done_arg arg = {.flags = flags | CHANNELS_DONE_FLAG_EXCHANGED};
    outcall_done done;
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    done = bench_make_done(want.call, 1, CHANNELS_OP_TOKEN_REFRESH, outcome);
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
}

static void t_chan_sync_gosweep_go_wrong_service_ignored(ctest_t *test) {
    chan_sync_gosweep_spec spec = {.channel = 1, .pub_number = 10, .call = 1, .service = 2,
                                   .operation = CHANNELS_OP_SEND};
    outcall_go event = chan_sync_gosweep_make_go(&spec);
    chan_sync_gosweep_expect_go_ignored(test, &event);
}

static void t_chan_sync_gosweep_go_wrong_operation_ignored(ctest_t *test) {
    chan_sync_gosweep_spec spec = {.channel = 1, .pub_number = 10, .call = 1, .service = 1,
                                   .operation = CHANNELS_OP_EDIT};
    outcall_go event = chan_sync_gosweep_make_go(&spec);
    chan_sync_gosweep_expect_go_ignored(test, &event);
}

static void t_chan_sync_gosweep_go_unknown_call_ignored(ctest_t *test) {
    chan_sync_gosweep_spec spec = {.channel = 1, .pub_number = 10, .call = 999, .service = 1,
                                   .operation = CHANNELS_OP_SEND};
    outcall_go event = chan_sync_gosweep_make_go(&spec);
    chan_sync_gosweep_expect_go_ignored(test, &event);
}

static void t_chan_sync_gosweep_go_mismatched_arg_ignored(ctest_t *test) {
    chan_sync_gosweep_spec spec = {.channel = 1, .pub_number = 10, .call = 1, .service = 1,
                                   .operation = CHANNELS_OP_SEND};
    outcall_go event = chan_sync_gosweep_make_go(&spec);
    channels_call_arg arg;
    memcpy(&arg, event.arg, sizeof arg);
    arg.pub_id[0] = 0x7f;
    memcpy(event.arg, &arg, sizeof arg);
    chan_sync_gosweep_expect_go_ignored(test, &event);
}

static void t_chan_sync_gosweep_go_reserved_nonzero_rejected(ctest_t *test) {
    chan_sync_gosweep_spec spec = {.channel = 1, .pub_number = 10, .call = 1, .service = 1,
                                   .operation = CHANNELS_OP_SEND};
    outcall_go event = chan_sync_gosweep_make_go(&spec);
    event.reserved[0] = 1;
    CHECK(test, chan_sync_gosweep_queue(test, 1, 10));
    CHECK(test, !chan_sync_gosweep_step_go(&event));
    CHECK_EQ_U64(test, chan_sync_bench_out_count(), 0);
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) == NULL);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 1).total, 1);
    chan_sync_gosweep_expect_next_goes(test, 1);
}

static void t_chan_sync_gosweep_go_earlier_item_sequence_ignored(ctest_t *test) {
    chan_sync_gosweep_reply reply = {.http_status = 200, .outcome = OUTCALL_OUTCOME_OK,
                                     .flags = CHANNELS_DONE_FLAG_EXCHANGED, .attempts = 1};
    chan_sync_gosweep_spec spec = {.channel = 1, .pub_number = 21, .call = 1, .service = 1,
                                   .operation = CHANNELS_OP_SEND};
    outcall_go event = chan_sync_gosweep_make_go(&spec);
    outcall_want want;
    chan_sync_gosweep_answer_started(test, 1, 20, &reply);
    CHECK(test, bench_queue_pub(21, 1, EDITORIAL_MODE_API));
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) == NULL);
    CHECK(test, chan_sync_gosweep_step_go(&event));
    CHECK_EQ_U64(test, chan_sync_bench_out_count(), 0);
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) == NULL);
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.call, 2);
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) != NULL);
}

static void t_chan_sync_gosweep_answered_event_ignored(ctest_t *test) {
    outcall_answered event;
    memset(&event, 0, sizeof event);
    CHECK(test, chan_sync_gosweep_queue(test, 1, 11));
    CHECK(test, chan_sync_bench_step(CHANNELS_OUTCALL_ANSWERED, &event, sizeof event));
    CHECK_EQ_U64(test, chan_sync_bench_out_count(), 0);
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) == NULL);
    chan_sync_gosweep_expect_next_goes(test, 1);
}

static void chan_sync_gosweep_answer_reply(ctest_t *test, const chan_sync_gosweep_reply *reply) {
    chan_sync_gosweep_answer_started(test, 1, 30, reply);
}

static void t_chan_sync_gosweep_done_ok_frees_slot(ctest_t *test) {
    chan_sync_gosweep_reply reply = {.http_status = 200, .outcome = OUTCALL_OUTCOME_OK,
                                     .flags = CHANNELS_DONE_FLAG_EXCHANGED, .attempts = 1};
    chan_sync_gosweep_answer_reply(test, &reply);
}

static void t_chan_sync_gosweep_done_refused_frees_slot(ctest_t *test) {
    chan_sync_gosweep_reply reply = {.http_status = 400, .outcome = OUTCALL_OUTCOME_REFUSED,
                                     .flags = CHANNELS_DONE_FLAG_EXCHANGED, .attempts = 1};
    chan_sync_gosweep_answer_reply(test, &reply);
}

static void t_chan_sync_gosweep_done_unreachable_frees_slot(ctest_t *test) {
    chan_sync_gosweep_reply reply = {.http_status = 0, .outcome = OUTCALL_OUTCOME_UNREACHABLE,
                                     .flags = CHANNELS_DONE_FLAG_EXCHANGED, .attempts = 1};
    chan_sync_gosweep_answer_reply(test, &reply);
}

static void t_chan_sync_gosweep_done_timeout_frees_slot(ctest_t *test) {
    chan_sync_gosweep_reply reply = {.http_status = 0, .outcome = OUTCALL_OUTCOME_TIMEOUT,
                                     .flags = CHANNELS_DONE_FLAG_EXCHANGED, .attempts = 1};
    chan_sync_gosweep_answer_reply(test, &reply);
}

static void t_chan_sync_gosweep_done_bad_answer_frees_slot(ctest_t *test) {
    chan_sync_gosweep_reply reply = {.http_status = 200, .outcome = OUTCALL_OUTCOME_BAD_ANSWER,
                                     .flags = CHANNELS_DONE_FLAG_EXCHANGED, .attempts = 1};
    chan_sync_gosweep_answer_reply(test, &reply);
}

static void t_chan_sync_gosweep_done_too_large_frees_slot(ctest_t *test) {
    chan_sync_gosweep_reply reply = {.http_status = 413, .outcome = OUTCALL_OUTCOME_TOO_LARGE,
                                     .flags = CHANNELS_DONE_FLAG_EXCHANGED, .attempts = 1};
    chan_sync_gosweep_answer_reply(test, &reply);
}

static void t_chan_sync_gosweep_done_unauthorized_frees_slot(ctest_t *test) {
    chan_sync_gosweep_reply reply = {.http_status = 401, .outcome = OUTCALL_OUTCOME_UNAUTHORIZED,
                                     .flags = CHANNELS_DONE_FLAG_EXCHANGED, .attempts = 1};
    chan_sync_gosweep_answer_reply(test, &reply);
}

static void t_chan_sync_gosweep_done_limited_frees_slot(ctest_t *test) {
    chan_sync_gosweep_reply reply = {.http_status = 429, .outcome = OUTCALL_OUTCOME_LIMITED,
                                     .flags = CHANNELS_DONE_FLAG_EXCHANGED, .attempts = 1};
    chan_sync_gosweep_answer_reply(test, &reply);
}

static void t_chan_sync_gosweep_done_not_configured_frees_slot(ctest_t *test) {
    chan_sync_gosweep_reply reply = {.http_status = 0, .outcome = OUTCALL_OUTCOME_NOT_CONFIGURED,
                                     .flags = CHANNELS_DONE_FLAG_EXCHANGED, .attempts = 1};
    chan_sync_gosweep_answer_reply(test, &reply);
}

static void t_chan_sync_gosweep_done_unknown_frees_slot(ctest_t *test) {
    chan_sync_gosweep_reply reply = {.http_status = 0, .outcome = OUTCALL_OUTCOME_UNKNOWN,
                                     .flags = CHANNELS_DONE_FLAG_EXCHANGED, .attempts = 1};
    chan_sync_gosweep_answer_reply(test, &reply);
}

static void t_chan_sync_gosweep_done_lost_frees_slot(ctest_t *test) {
    chan_sync_gosweep_reply reply = {.http_status = 0, .outcome = OUTCALL_OUTCOME_LOST,
                                     .flags = CHANNELS_DONE_FLAG_EXCHANGED, .attempts = 1};
    chan_sync_gosweep_answer_reply(test, &reply);
}

static void t_chan_sync_gosweep_done_outcome_above_max_frees_slot(ctest_t *test) {
    chan_sync_gosweep_reply reply = {.http_status = 0, .outcome = 13,
                                     .flags = CHANNELS_DONE_FLAG_EXCHANGED, .attempts = 1};
    chan_sync_gosweep_answer_reply(test, &reply);
}

static void t_chan_sync_gosweep_restart_frees_in_flight(ctest_t *test) {
    CHECK(test, chan_sync_gosweep_queue(test, 1, 40));
    CHECK(test, bench_tick(0));
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) != NULL);
    CHECK(test, bench_leaves(1));
    CHECK(test, chan_sync_bench_start(2));
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) == NULL);
}

static void t_chan_sync_gosweep_second_go_in_flight_not_counted_twice(ctest_t *test) {
    chan_sync_gosweep_spec spec = {.channel = 1, .pub_number = 50, .service = 1,
                                   .operation = CHANNELS_OP_SEND};
    outcall_go event;
    outcall_want want;
    const chan_sync_item *flying;
    CHECK(test, chan_sync_gosweep_queue(test, 1, 50));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    spec.call = want.call;
    event = chan_sync_gosweep_make_go(&spec);
    flying = chan_sync_in_flight(chan_sync_bench_book(), 1);
    CHECK(test, flying != NULL);
    CHECK(test, chan_sync_gosweep_step_go(&event));
    CHECK(test, chan_sync_gosweep_step_go(&event));
    CHECK_EQ_U64(test, chan_sync_bench_out_count(), 0);
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) == flying);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void chan_sync_gosweep_open_two_channels(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(1, 1, EDITORIAL_CLASS_RECORD_ONLY, 0));
    CHECK(test, bench_add_channel(2, 2, EDITORIAL_CLASS_RECORD_ONLY, 0));
    CHECK(test, bench_set_switch(1, 1));
    CHECK(test, bench_set_switch(2, 1));
    CHECK(test, bench_queue_pub(60, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_queue_pub(61, 2, EDITORIAL_MODE_API));
}

static void t_chan_sync_gosweep_go_on_one_channel_does_not_block_another(ctest_t *test) {
    chan_sync_gosweep_spec spec = {.channel = 1, .pub_number = 60, .call = 1, .service = 1,
                                   .operation = CHANNELS_OP_SEND};
    outcall_go event = chan_sync_gosweep_make_go(&spec);
    chan_sync_gosweep_open_two_channels(test);
    CHECK(test, chan_sync_gosweep_step_go(&event));
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) == NULL);
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 2) == NULL);
    CHECK(test, bench_tick(0));
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) != NULL);
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 2) != NULL);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 2);
}

static void t_chan_sync_gosweep_refresh_go_ignored_before_tick(ctest_t *test) {
    chan_sync_gosweep_spec spec = {.channel = 1, .pub_number = 70, .call = 9, .service = 1,
                                   .operation = CHANNELS_OP_TOKEN_REFRESH};
    outcall_go event = chan_sync_gosweep_make_go(&spec);
    chan_sync_gosweep_start_refresh(test, 70);
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) == NULL);
    CHECK(test, chan_sync_gosweep_step_go(&event));
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) == NULL);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 1)->refresh_pending, 1);
    CHECK(test, bench_tick(0));
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) != NULL);
    CHECK_EQ_U64(test, chan_sync_in_flight(chan_sync_bench_book(), 1)->operation, CHANNELS_OP_TOKEN_REFRESH);
}

static void t_chan_sync_gosweep_refresh_done_captured_frees_slot(ctest_t *test) {
    chan_sync_gosweep_start_refresh(test, 71);
    CHECK(test, bench_tick(0));
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) != NULL);
    chan_sync_gosweep_answer_refresh(test, OUTCALL_OUTCOME_OK, CHANNELS_DONE_FLAG_CAPTURED);
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) == NULL);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 1)->halted, 0);
}

static void t_chan_sync_gosweep_refresh_done_failure_frees_slot(ctest_t *test) {
    chan_sync_gosweep_start_refresh(test, 72);
    CHECK(test, bench_tick(0));
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) != NULL);
    chan_sync_gosweep_answer_refresh(test, OUTCALL_OUTCOME_TIMEOUT, 0);
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) == NULL);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 1)->halted, 1);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 1);
}

static void t_chan_sync_gosweep_refresh_restart_frees_slot(ctest_t *test) {
    chan_sync_gosweep_start_refresh(test, 73);
    CHECK(test, bench_tick(0));
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) != NULL);
    CHECK(test, bench_leaves(1));
    CHECK(test, chan_sync_bench_start(2));
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 1) == NULL);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 1)->halted, 1);
    CHECK_EQ_U64(test, chan_sync_channel_of(chan_sync_bench_book(), 1)->refresh_used, 1);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

CTEST_SUITE("chan_sync_gosweep",
            {"go_wrong_service_ignored", t_chan_sync_gosweep_go_wrong_service_ignored},
            {"go_wrong_operation_ignored", t_chan_sync_gosweep_go_wrong_operation_ignored},
            {"go_unknown_call_ignored", t_chan_sync_gosweep_go_unknown_call_ignored},
            {"go_mismatched_arg_ignored", t_chan_sync_gosweep_go_mismatched_arg_ignored},
            {"go_reserved_nonzero_rejected", t_chan_sync_gosweep_go_reserved_nonzero_rejected},
            {"go_earlier_item_sequence_ignored", t_chan_sync_gosweep_go_earlier_item_sequence_ignored},
            {"answered_event_ignored", t_chan_sync_gosweep_answered_event_ignored},
            {"done_ok_frees_slot", t_chan_sync_gosweep_done_ok_frees_slot},
            {"done_refused_frees_slot", t_chan_sync_gosweep_done_refused_frees_slot},
            {"done_unreachable_frees_slot", t_chan_sync_gosweep_done_unreachable_frees_slot},
            {"done_timeout_frees_slot", t_chan_sync_gosweep_done_timeout_frees_slot},
            {"done_bad_answer_frees_slot", t_chan_sync_gosweep_done_bad_answer_frees_slot},
            {"done_too_large_frees_slot", t_chan_sync_gosweep_done_too_large_frees_slot},
            {"done_unauthorized_frees_slot", t_chan_sync_gosweep_done_unauthorized_frees_slot},
            {"done_limited_frees_slot", t_chan_sync_gosweep_done_limited_frees_slot},
            {"done_not_configured_frees_slot", t_chan_sync_gosweep_done_not_configured_frees_slot},
            {"done_unknown_frees_slot", t_chan_sync_gosweep_done_unknown_frees_slot},
            {"done_lost_frees_slot", t_chan_sync_gosweep_done_lost_frees_slot},
            {"done_outcome_above_max_frees_slot", t_chan_sync_gosweep_done_outcome_above_max_frees_slot},
            {"restart_frees_in_flight", t_chan_sync_gosweep_restart_frees_in_flight},
            {"second_go_in_flight_not_counted_twice",
             t_chan_sync_gosweep_second_go_in_flight_not_counted_twice},
            {"go_on_one_channel_does_not_block_another",
             t_chan_sync_gosweep_go_on_one_channel_does_not_block_another},
            {"refresh_go_ignored_before_tick", t_chan_sync_gosweep_refresh_go_ignored_before_tick},
            {"refresh_done_captured_frees_slot", t_chan_sync_gosweep_refresh_done_captured_frees_slot},
            {"refresh_done_failure_frees_slot", t_chan_sync_gosweep_refresh_done_failure_frees_slot},
            {"refresh_restart_frees_slot", t_chan_sync_gosweep_refresh_restart_frees_slot})
