#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

static void t_switch_starts_off_and_blocks_due_publication(ctest_t *test) {
    chan_sync_waiting_info wait;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(1, 1, EDITORIAL_CLASS_RECORD_ONLY, 0));
    CHECK(test, !chan_sync_switch_is_on(bench_book(), 1));
    CHECK(test, bench_queue_pub(10, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_STARTED), 0);
    wait = chan_sync_waiting(bench_book(), 1);
    CHECK_EQ_U64(test, wait.total, 1);
    CHECK_EQ_U64(test, wait.switch_off, 1);
    CHECK_EQ_I64(test, wait.reason, CHAN_WAIT_SWITCH_OFF);
}

static void t_turning_switch_on_emits_one_outcall_want(ctest_t *test) {
    outcall_want want;
    channels_call_arg arg;
    uint8_t expected_id[16];
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(3, 3, EDITORIAL_CLASS_LISTING, 0));
    CHECK(test, bench_queue_pub(20, 3, EDITORIAL_MODE_API));
    CHECK(test, bench_set_switch(3, 1));
    CHECK(test, chan_sync_switch_is_on(bench_book(), 3));
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_STARTED), 1);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.service, 3);
    CHECK_EQ_U64(test, want.operation, 1);
    CHECK_EQ_U64(test, want.attempts_max, 1);
    CHECK_EQ_U64(test, want.budget_ms, 10000);
    memcpy(&arg, want.arg, sizeof arg);
    bench_make_id(expected_id, 20);
    CHECK_EQ_I64(test, memcmp(arg.pub_id, expected_id, 16), 0);
    CHECK_EQ_U64(test, arg.attempt, 1);
    CHECK_EQ_U64(test, arg.channel, 3);
}

static void setup_two_busy_channels(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(1, 1, EDITORIAL_CLASS_RECORD_ONLY, 0));
    CHECK(test, bench_add_channel(3, 3, EDITORIAL_CLASS_LISTING, 0));
    CHECK(test, bench_set_switch(1, 1));
    CHECK(test, bench_set_switch(3, 1));
    CHECK(test, bench_queue_pub(1, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_queue_pub(2, 1, EDITORIAL_MODE_API));
    CHECK(test, bench_queue_pub(3, 3, EDITORIAL_MODE_API));
}

static void t_one_in_flight_per_channel_with_two_channels_busy(ctest_t *test) {
    outcall_want first_want;
    outcall_want second_want;
    setup_two_busy_channels(test);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 2);
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &first_want, sizeof first_want));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 1, &second_want, sizeof second_want));
    CHECK_EQ_U64(test, first_want.service, 1);
    CHECK_EQ_U64(test, second_want.service, 3);
    CHECK(test, chan_sync_in_flight(bench_book(), 1) != NULL);
    CHECK(test, chan_sync_in_flight(bench_book(), 3) != NULL);
    CHECK_EQ_U64(test, chan_sync_waiting(bench_book(), 1).busy, 1);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void t_manual_and_desk_publications_are_ignored(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_mode_channel(6, EDITORIAL_MODE_MANUAL, EDITORIAL_CLASS_MANUAL));
    CHECK(test, bench_add_mode_channel(7, EDITORIAL_MODE_DESK, EDITORIAL_CLASS_DESK));
    CHECK(test, bench_set_switch(6, 1));
    CHECK(test, bench_set_switch(7, 1));
    CHECK(test, bench_queue_pub(1, 6, EDITORIAL_MODE_MANUAL));
    CHECK(test, bench_queue_pub(2, 7, EDITORIAL_MODE_DESK));
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, bench_book()->ignored, 2);
    CHECK_EQ_U64(test, chan_sync_waiting(bench_book(), 6).total, 0);
    CHECK_EQ_U64(test, chan_sync_waiting(bench_book(), 7).total, 0);
}

static void setup_two_step(ctest_t *test, outcall_want *want) {
    channels_done_arg quota_arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .error_code = 0, .expires_in_s = 100};
    outcall_done done;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(5, 5, EDITORIAL_CLASS_LISTING, EDITORIAL_CHAN_TWO_STEP));
    CHECK(test, bench_set_switch(5, 1));
    CHECK(test, bench_queue_pub(55, 5, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, want, sizeof *want));
    CHECK_EQ_U64(test, want->operation, CHANNELS_OP_CHECK);
    done = bench_make_done(want->call, 5, CHANNELS_OP_CHECK, OUTCALL_OUTCOME_OK);
    done = bench_done_with_arg(&done, &quota_arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, want, sizeof *want));
}

static void t_a_rejected_container_refuses_no_post(ctest_t *test) {
    channels_done_arg sent = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .remote_id_bytes = 5, .remote_id = "ctr42"};
    channels_done_arg seen = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .check_verdict = CHANNELS_CHECK_REJECTED_AFTER};
    outcall_want want;
    outcall_done done;
    setup_two_step(test, &want);
    done = bench_make_done(want.call, 5, CHANNELS_OP_SEND, OUTCALL_OUTCOME_LOST);
    done = bench_done_with_arg(&done, &sent);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_tick(0) && bench_tick(59));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, CHANNELS_OP_CHECK);
    done = bench_make_done(want.call, 5, CHANNELS_OP_CHECK, OUTCALL_OUTCOME_OK);
    done = bench_done_with_arg(&done, &seen);
    CHECK(test, bench_answer(&done));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0);
    CHECK_EQ_U64(test, chan_sync_waiting(bench_book(), 5).total, 1);
}

static void t_two_step_channel_runs_container_then_publish_separately(ctest_t *test) {
    outcall_want want;
    channels_call_arg call_arg;
    channels_done_arg done_arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .remote_id_bytes = 5, .remote_id = "ctr42"};
    outcall_done done;
    channels_ended ended;
    char tail[32];
    bench_tail_buf tail_buf = {.fixed = &ended, .fixed_len = sizeof ended, .tail = tail, .tail_cap = sizeof tail};
    setup_two_step(test, &want);
    CHECK_EQ_U64(test, want.operation, 1);
    done = bench_make_done(want.call, 5, 1, OUTCALL_OUTCOME_OK);
    done = bench_done_with_arg(&done, &done_arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output_tail(CHANNELS_ENDED, 0, &tail_buf));
    CHECK_EQ_U64(test, ended.result, 8);
    CHECK_EQ_STR(test, tail, "ctr42");
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, 6);
    memcpy(&call_arg, want.arg, sizeof call_arg);
    CHECK_EQ_U64(test, call_arg.step, 2);
    CHECK_EQ_I64(test, memcmp(call_arg.ref, "ctr42", 5), 0);
}

static void t_unknown_time_tick_emits_no_call(ctest_t *test) {
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(1, 1, EDITORIAL_CLASS_RECORD_ONLY, 0));
    CHECK(test, bench_set_switch(1, 1));
    CHECK(test, bench_queue_pub(7, 1, EDITORIAL_MODE_API));
    bench_set_unknown_time();
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_STARTED), 0);
}

static void story_refusal_case(ctest_t *test, uint32_t num, uint8_t code, uint8_t reason) {
    outcall_want want;
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_NOT_SENT, .error_code = code};
    outcall_done done;
    channels_story_refused story;
    uint8_t expected[16];
    int matched;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(5u, 5u, EDITORIAL_CLASS_LISTING, 0));
    CHECK(test, bench_set_switch(5u, 1u));
    CHECK(test, bench_queue_pub(num, 5u, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    done = bench_make_done(want.call, 5u, CHANNELS_OP_SEND, OUTCALL_OUTCOME_REFUSED);
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    bench_make_id(expected, num);
    CHECK(test, bench_find_output(CHANNELS_STORY_REFUSED, 0, &story, sizeof story));
    matched = memcmp(story.pub_id, expected, sizeof expected) == 0;
    CHECK(test, matched);
    CHECK_EQ_U64(test, story.channel, 5u);
    CHECK_EQ_U64(test, story.reason, reason);
}

static void story_far_side_case(ctest_t *test) {
    outcall_want want;
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED,
                             .error_code = CHANNELS_REFUSE_STORY_NO_IMAGE};
    outcall_done done;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(5u, 5u, EDITORIAL_CLASS_LISTING, 0));
    CHECK(test, bench_set_switch(5u, 1u));
    CHECK(test, bench_queue_pub(72u, 5u, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    done = bench_make_done(want.call, 5u, CHANNELS_OP_SEND, OUTCALL_OUTCOME_REFUSED);
    done.http_status = 400;
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_STORY_REFUSED), 0u);
}

static void t_chan_story_refusal_emits_reason_event(ctest_t *test) {
    story_refusal_case(test, 70u, CHANNELS_REFUSE_STORY_NO_IMAGE, 1u);
    story_refusal_case(test, 71u, CHANNELS_REFUSE_STORY_MANY_IMAGES, 2u);
}

static void t_chan_story_far_side_code_not_emitted(ctest_t *test) {
    story_far_side_case(test);
}

CTEST_SUITE("chan_sync_flow",
            {"switch_starts_off_and_blocks_due_publication", t_switch_starts_off_and_blocks_due_publication},
            {"turning_switch_on_emits_one_outcall_want", t_turning_switch_on_emits_one_outcall_want},
            {"one_in_flight_per_channel_with_two_channels_busy", t_one_in_flight_per_channel_with_two_channels_busy},
            {"manual_and_desk_publications_are_ignored", t_manual_and_desk_publications_are_ignored},
            {"a_rejected_container_refuses_no_post", t_a_rejected_container_refuses_no_post},
            {"two_step_channel_runs_container_then_publish_separately",
             t_two_step_channel_runs_container_then_publish_separately},
            {"unknown_time_tick_emits_no_call", t_unknown_time_tick_emits_no_call},
            {"story_refusal_emits_reason_event", t_chan_story_refusal_emits_reason_event},
            {"story_far_side_code_not_emitted", t_chan_story_far_side_code_not_emitted})
