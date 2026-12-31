#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_sync/tests/chan_sync_bench.h"

static outcall_want seed_in_flight_and_restart(ctest_t *test, uint8_t channel, uint8_t cls, uint16_t flags) {
    outcall_want want;
    memset(&want, 0, sizeof want);
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(channel, channel, cls, flags));
    CHECK(test, bench_set_switch(channel, 1));
    CHECK(test, bench_queue_pub(50, channel, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK(test, bench_leaves(channel));
    CHECK(test, chan_sync_bench_start(2));
    return want;
}

static void t_restart_with_listing_in_flight_runs_check_first(ctest_t *test) {
    channels_ended ended;
    channels_check_wanted wanted;
    outcall_want check_want;
    (void)seed_in_flight_and_restart(test, 2, EDITORIAL_CLASS_LISTING, 0);
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, 7);
    CHECK_EQ_U64(test, ended.reason, 1);
    CHECK(test, bench_find_output(CHANNELS_CHECK_WANTED, 0, &wanted, sizeof wanted));
    CHECK_EQ_U64(test, wanted.check_number, 1);
    CHECK_EQ_U64(test, wanted.wait_s, 60);
    CHECK(test, bench_tick(0));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, bench_tick(59));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &check_want, sizeof check_want));
    CHECK_EQ_U64(test, check_want.operation, 4);
}

static void t_restart_listing_check_absent_looks_again_and_never_repeats(ctest_t *test) {
    const uint32_t waits[5] = {60, 120, 240, 480, 900};
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .check_verdict = CHANNELS_CHECK_ABSENT};
    channels_alert alert;
    (void)seed_in_flight_and_restart(test, 2, EDITORIAL_CLASS_LISTING, 0);
    for (uint32_t idx = 0; idx < 5; idx++) {
        outcall_want want;
        outcall_done done;
        channels_check_result check_res;
        CHECK(test, bench_tick(0));
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
        CHECK(test, bench_tick(waits[idx] - 1));
        CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
        CHECK_EQ_U64(test, want.operation, 4);
        done = bench_make_done(want.call, 2, 4, OUTCALL_OUTCOME_OK);
        done = bench_done_with_arg(&done, &arg);
        CHECK(test, bench_answer(&done));
        CHECK(test, bench_find_output(CHANNELS_CHECK_RESULT, 0, &check_res, sizeof check_res));
        CHECK_EQ_U64(test, check_res.verdict, 2);
        CHECK_EQ_U64(test, check_res.check_number, idx + 1u);
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0);
    }
    CHECK(test, bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, 4);
    CHECK_EQ_U64(test, alert.stopped, 0);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 2).total, 0);
    CHECK(test, bench_tick(3600));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void t_restart_listing_check_present_ends_live(ctest_t *test) {
    outcall_want check_want;
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .check_verdict = CHANNELS_CHECK_PRESENT,
                             .remote_id_bytes = 4, .remote_id = "ok77"};
    outcall_done done;
    channels_ended ended;
    char tail[16];
    bench_tail_buf tail_buf = {.fixed = &ended, .fixed_len = sizeof ended, .tail = tail, .tail_cap = sizeof tail};
    (void)seed_in_flight_and_restart(test, 2, EDITORIAL_CLASS_LISTING, 0);
    CHECK(test, bench_tick(0));
    CHECK(test, bench_tick(59));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &check_want, sizeof check_want));
    done = bench_make_done(check_want.call, 2, 4, OUTCALL_OUTCOME_OK);
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output_tail(CHANNELS_ENDED, 0, &tail_buf));
    CHECK_EQ_U64(test, ended.result, 1);
    CHECK_EQ_STR(test, tail, "ok77");
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 2).total, 0);
}

static void t_restart_listing_exhausts_five_checks_then_alerts(ctest_t *test) {
    const uint32_t waits[5] = {60, 120, 240, 480, 900};
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .check_verdict = CHANNELS_CHECK_UNSURE};
    channels_alert alert;
    (void)seed_in_flight_and_restart(test, 2, EDITORIAL_CLASS_LISTING, 0);
    for (uint32_t idx = 0; idx < 5; idx++) {
        outcall_want check_want;
        outcall_done done;
        CHECK(test, bench_tick(0));
        CHECK(test, bench_tick(waits[idx] - 1));
        CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &check_want, sizeof check_want));
        CHECK_EQ_U64(test, check_want.operation, 4);
        done = bench_make_done(check_want.call, 2, 4, OUTCALL_OUTCOME_OK);
        done = bench_done_with_arg(&done, &arg);
        CHECK(test, bench_answer(&done));
    }
    CHECK(test, bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, 4);
    CHECK_EQ_U64(test, alert.stopped, 0);
    CHECK_EQ_U64(test, chan_sync_waiting(chan_sync_bench_book(), 2).total, 0);
}

static void t_restart_record_only_escalates_never_repeats(ctest_t *test) {
    channels_ended ended;
    channels_alert alert;
    (void)seed_in_flight_and_restart(test, 1, EDITORIAL_CLASS_RECORD_ONLY, 0);
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, 7);
    CHECK_EQ_U64(test, ended.reason, 1);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_CHECK_WANTED), 0);
    CHECK(test, bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, 4);
    CHECK_EQ_U64(test, alert.stopped, 0);
    CHECK(test, bench_tick(60));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void t_restart_neither_escalates_never_repeats(ctest_t *test) {
    channels_ended ended;
    channels_alert alert;
    (void)seed_in_flight_and_restart(test, 4, EDITORIAL_CLASS_NEITHER, 0);
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, 7);
    CHECK_EQ_U64(test, ended.reason, 1);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_CHECK_WANTED), 0);
    CHECK(test, bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, 4);
    CHECK_EQ_U64(test, alert.stopped, 0);
    CHECK(test, bench_tick(60));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void start_two_step_quota_reply(ctest_t *test, outcall_want *want) {
    channels_done_arg quota_arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .error_code = 0, .expires_in_s = 100};
    outcall_done done;
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, want, sizeof *want));
    done = bench_make_done(want->call, 5, CHANNELS_OP_CHECK, OUTCALL_OUTCOME_OK);
    done = bench_done_with_arg(&done, &quota_arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, want, sizeof *want));
}

static void start_two_step_step2(ctest_t *test) {
    outcall_want want;
    channels_done_arg step1_arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .remote_id_bytes = 4, .remote_id = "c123"};
    outcall_done done;
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(5, 5, EDITORIAL_CLASS_LISTING, EDITORIAL_CHAN_TWO_STEP));
    CHECK(test, bench_set_switch(5, 1));
    CHECK(test, bench_queue_pub(80, 5, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    start_two_step_quota_reply(test, &want);
    done = bench_make_done(want.call, 5, 1, OUTCALL_OUTCOME_OK);
    done = bench_done_with_arg(&done, &step1_arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, 6);
}

static void t_restart_two_step_step2_checks_step2_only(ctest_t *test) {
    static outcall_want check_want;
    channels_call_arg call_arg;
    start_two_step_step2(test);
    CHECK(test, bench_leaves(5));
    CHECK(test, chan_sync_bench_start(2));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_tick(59));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &check_want, sizeof check_want));
    CHECK_EQ_U64(test, check_want.operation, 4);
    memcpy(&call_arg, check_want.arg, sizeof call_arg);
    CHECK_EQ_U64(test, call_arg.step, 2);
    CHECK_EQ_I64(test, memcmp(call_arg.ref, "c123", 4), 0);
}

static outcall_want queued_and_restart(ctest_t *test, uint8_t cls) {
    outcall_want want = {0};
    CHECK(test, chan_sync_bench_open());
    CHECK(test, bench_add_channel(2, 2, cls, 0));
    CHECK(test, bench_set_switch(2, 1));
    CHECK(test, bench_queue_pub(50, 2, EDITORIAL_MODE_API));
    CHECK(test, bench_tick(0));
    CHECK(test, bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    for (uint64_t starts = 2; starts < 4u; starts++) {
        CHECK(test, chan_sync_bench_start(starts));
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0);
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 0);
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_CHECK_WANTED), 0);
    }
    return want;
}

static void t_restart_before_the_call_left_keeps_it(ctest_t *test) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .remote_id_bytes = 4, .remote_id = "ok77"};
    for (uint8_t cls = 0; cls <= EDITORIAL_CLASS_DESK; cls++) {
        outcall_want want = queued_and_restart(test, cls);
        outcall_done done = bench_make_done(want.call, 2, want.operation, OUTCALL_OUTCOME_OK);
        channels_ended ended = {0};
        CHECK(test, bench_tick(0));
        CHECK_EQ_U64(test, bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
        done = bench_done_with_arg(&done, &arg);
        CHECK(test, bench_answer(&done));
        CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
        CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_LIVE);
        CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 2) == NULL);
    }
}

static void t_restart_after_a_kept_call_left_asks_again(ctest_t *test) {
    (void)queued_and_restart(test, EDITORIAL_CLASS_RECORD_ONLY);
    CHECK(test, bench_leaves(2));
    CHECK(test, chan_sync_bench_start(4));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 1);
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ALERT), 1);
}

static void step_go(ctest_t *test, const outcall_want *want, uint32_t which) {
    outcall_go event = {.starts = 1, .call = want->call, .service = want->service, .operation = want->operation, .budget_ms = 1, .attempt = 1};
    if (which == 1u) event.call += 1u;
    if (which == 2u) event.operation = CHANNELS_OP_CHECK;
    CHECK(test, chan_sync_bench_step(CHANNELS_OUTCALL_GO, &event, sizeof event));
}

static void t_restart_only_its_own_go_says_that_a_call_left(ctest_t *test) {
    outcall_want want = queued_and_restart(test, EDITORIAL_CLASS_RECORD_ONLY);
    for (uint32_t which = 1; which < 3u; which++) step_go(test, &want, which);
    CHECK(test, chan_sync_bench_start(4));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 0);
    step_go(test, &want, 0);
    CHECK(test, chan_sync_bench_start(5));
    CHECK_EQ_U64(test, bench_count_kind(CHANNELS_ENDED), 1);
}

static void t_restart_a_call_keeps_its_answer_when_the_service_changes(ctest_t *test) {
    channels_done_arg arg = {.flags = CHANNELS_DONE_FLAG_EXCHANGED, .remote_id_bytes = 4, .remote_id = "ok77"};
    outcall_want want = queued_and_restart(test, EDITORIAL_CLASS_RECORD_ONLY);
    outcall_done done = bench_make_done(want.call, 2, want.operation, OUTCALL_OUTCOME_OK);
    channels_ended ended = {0};
    CHECK(test, bench_add_channel(2, 4, EDITORIAL_CLASS_RECORD_ONLY, 0));
    step_go(test, &want, 0);
    CHECK_EQ_U64(test, chan_sync_in_flight(chan_sync_bench_book(), 2)->has_left, 1);
    done = bench_done_with_arg(&done, &arg);
    CHECK(test, bench_answer(&done));
    CHECK(test, bench_find_output(CHANNELS_ENDED, 0, &ended, sizeof ended));
    CHECK_EQ_U64(test, ended.result, CHANNELS_RESULT_LIVE);
    CHECK(test, chan_sync_in_flight(chan_sync_bench_book(), 2) == NULL);
}

CTEST_SUITE("chan_sync_restart",
            {"a_call_keeps_its_answer_when_the_service_changes", t_restart_a_call_keeps_its_answer_when_the_service_changes},
            {"restart_before_the_call_left_keeps_it", t_restart_before_the_call_left_keeps_it},
            {"restart_after_a_kept_call_left_asks_again", t_restart_after_a_kept_call_left_asks_again},
            {"restart_only_its_own_go_says_that_a_call_left", t_restart_only_its_own_go_says_that_a_call_left},
            {"restart_with_listing_in_flight_runs_check_first", t_restart_with_listing_in_flight_runs_check_first},
            {"restart_listing_check_absent_looks_again_and_never_repeats",
             t_restart_listing_check_absent_looks_again_and_never_repeats},
            {"restart_listing_check_present_ends_live", t_restart_listing_check_present_ends_live},
            {"restart_listing_exhausts_five_checks_then_alerts", t_restart_listing_exhausts_five_checks_then_alerts},
            {"restart_record_only_escalates_never_repeats", t_restart_record_only_escalates_never_repeats},
            {"restart_neither_escalates_never_repeats", t_restart_neither_escalates_never_repeats},
            {"restart_two_step_step2_checks_step2_only", t_restart_two_step_step2_checks_step2_only})
