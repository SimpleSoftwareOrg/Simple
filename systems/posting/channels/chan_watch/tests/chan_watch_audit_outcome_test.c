#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"

static bool chan_watch_audit_setup_live(uint32_t pub_num) {
    if (!chan_watch_bench_open()) return false;
    if (!chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING)) return false;
    return chan_watch_bench_pub_live(pub_num, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "ext");
}

static void chan_watch_audit_expect_wait(ctest_t *test, uint32_t pub_num, uint32_t expected_wait_s) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    chan_watch_pub_view view;
    chan_watch_bench_make_id(pub_id, pub_num);
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, view.next_check_s, expected_wait_s);
}

static uint32_t chan_watch_audit_start_after(ctest_t *test, uint32_t wait_s) {
    outcall_want want;
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(wait_s - 1));
    CHECK(test, chan_watch_bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    return want.call;
}

static void chan_watch_audit_expect_no_outcome_emitted(ctest_t *test) {
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_CONFIRMED), 0);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_GONE), 0);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_REJECTED_AFTER), 0);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_ALERT), 0);
}

static void chan_watch_audit_t_error_outcome_clears_absent_count_and_waits_60(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    outcall_done done_event;
    chan_watch_pub_view view;
    uint32_t call;
    CHECK(test, chan_watch_audit_setup_live(80));
    chan_watch_bench_make_id(pub_id, 80);
    call = chan_watch_audit_start_after(test, 600);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_ABSENT);
    CHECK(test, chan_watch_bench_answer(&done_event));
    call = chan_watch_audit_start_after(test, 600);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_TIMEOUT, CHANNELS_CHECK_NONE);
    CHECK(test, chan_watch_bench_answer(&done_event));
    chan_watch_audit_expect_no_outcome_emitted(test);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, view.absent_count, 0);
    CHECK_EQ_U64(test, view.next_check_s, 60);
}

static void chan_watch_audit_t_error_backoff_doubles_and_caps_at_900(ctest_t *test) {
    uint32_t waits[6] = {60, 120, 240, 480, 900, 900};
    uint32_t call;
    CHECK(test, chan_watch_audit_setup_live(81));
    call = chan_watch_audit_start_after(test, 600);
    for (uint32_t index = 0; index < 6; index++) {
        outcall_done done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_TIMEOUT,
                                                             CHANNELS_CHECK_NONE);
        CHECK(test, chan_watch_bench_answer(&done_event));
        chan_watch_audit_expect_wait(test, 81, waits[index]);
        if (index < 5) call = chan_watch_audit_start_after(test, waits[index]);
    }
}

static void chan_watch_audit_answer_absent(ctest_t *test, uint32_t call) {
    outcall_done done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_ABSENT);
    CHECK(test, chan_watch_bench_answer(&done_event));
}

static void chan_watch_audit_t_unsure_between_absents_breaks_streak(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    outcall_done done_event;
    chan_watch_pub_view view;
    uint32_t call;
    CHECK(test, chan_watch_audit_setup_live(82));
    chan_watch_bench_make_id(pub_id, 82);
    call = chan_watch_audit_start_after(test, 600);
    chan_watch_audit_answer_absent(test, call);
    call = chan_watch_audit_start_after(test, 600);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_UNSURE);
    CHECK(test, chan_watch_bench_answer(&done_event));
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.absent_count, 0);
    CHECK_EQ_U64(test, view.next_check_s, 60);
    call = chan_watch_audit_start_after(test, 60);
    chan_watch_audit_answer_absent(test, call);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_GONE), 0);
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, view.absent_count, 1);
    CHECK_EQ_U64(test, view.next_check_s, 600);
    call = chan_watch_audit_start_after(test, 600);
    chan_watch_audit_answer_absent(test, call);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_GONE), 1);
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_GONE);
}

static void chan_watch_audit_check_rate_limit(ctest_t *test, uint32_t pub_num, uint32_t retry_after_s,
                                              uint32_t expected_hold_s) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    outcall_done done_event;
    chan_watch_channel_info info;
    chan_watch_pub_view view;
    uint32_t call;
    CHECK(test, chan_watch_audit_setup_live(pub_num));
    chan_watch_bench_make_id(pub_id, pub_num);
    call = chan_watch_audit_start_after(test, 600);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_LIMITED, CHANNELS_CHECK_NONE);
    done_event.retry_after_s = retry_after_s;
    CHECK(test, chan_watch_bench_answer(&done_event));
    info = chan_watch_of_channel(chan_watch_bench_book(), 3);
    CHECK_EQ_U64(test, info.hold_s, expected_hold_s);
    chan_watch_audit_expect_no_outcome_emitted(test);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, view.absent_count, 0);
}

static void chan_watch_audit_t_rate_limit_retry_after_zero_holds_360(ctest_t *test) {
    chan_watch_audit_check_rate_limit(test, 90, 0, 360);
}

static void chan_watch_audit_t_rate_limit_retry_after_360_holds_360(ctest_t *test) {
    chan_watch_audit_check_rate_limit(test, 91, 360, 360);
}

static void chan_watch_audit_t_rate_limit_retry_after_7200_clamps_3600(ctest_t *test) {
    chan_watch_audit_check_rate_limit(test, 92, 7200, 3600);
}

static void chan_watch_audit_t_queue_busy_attempts_zero_waits_five(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    outcall_done done_event;
    chan_watch_channel_info info;
    chan_watch_pub_view view;
    uint32_t call;
    CHECK(test, chan_watch_audit_setup_live(93));
    chan_watch_bench_make_id(pub_id, 93);
    call = chan_watch_audit_start_after(test, 600);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_ABSENT);
    CHECK(test, chan_watch_bench_answer(&done_event));
    call = chan_watch_audit_start_after(test, 600);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_LIMITED, CHANNELS_CHECK_NONE);
    done_event.attempts = 0;
    done_event.retry_after_s = 120;
    CHECK(test, chan_watch_bench_answer(&done_event));
    info = chan_watch_of_channel(chan_watch_bench_book(), 3);
    CHECK_EQ_U64(test, info.hold_s, 0);
    chan_watch_audit_expect_no_outcome_emitted(test);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, view.absent_count, 1);
    CHECK_EQ_U64(test, view.next_check_s, 5);
}

static void chan_watch_audit_t_absent_count_16_saturates_on_absent(ctest_t *test) {
    static chan_watch_book modified;
    uint8_t pub_id[CHANNELS_ID_BYTES];
    outcall_done done_event;
    channels_gone gone;
    uint32_t call;
    CHECK(test, chan_watch_audit_setup_live(104));
    chan_watch_bench_make_id(pub_id, 104);
    modified = *chan_watch_bench_book();
    modified.items[0].absent_count = 16;
    CHECK(test, chan_watch_bench_preset(&modified));
    call = chan_watch_audit_start_after(test, 600);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_ABSENT);
    CHECK(test, chan_watch_bench_answer(&done_event));
    CHECK(test, chan_watch_bench_find_output(CHANNELS_GONE, 0, &gone, sizeof gone));
    CHECK_EQ_U64(test, gone.absent_count, 16);
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), pub_id).state, CHAN_WATCH_STATE_GONE);
}

static void chan_watch_audit_t_error_count_255_saturates(ctest_t *test) {
    static chan_watch_book modified;
    outcall_done done_event;
    uint32_t call;
    CHECK(test, chan_watch_audit_setup_live(105));
    modified = *chan_watch_bench_book();
    modified.items[0].error_count = 255;
    CHECK(test, chan_watch_bench_preset(&modified));
    call = chan_watch_audit_start_after(test, 600);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_TIMEOUT, CHANNELS_CHECK_NONE);
    CHECK(test, chan_watch_bench_answer(&done_event));
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].error_count, 255);
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].wait_s, 900);
}

static void chan_watch_audit_t_rate_limit_preserves_absent_count_one(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    outcall_done done_event;
    chan_watch_pub_view view;
    uint32_t call;
    CHECK(test, chan_watch_audit_setup_live(106));
    chan_watch_bench_make_id(pub_id, 106);
    call = chan_watch_audit_start_after(test, 600);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_ABSENT);
    CHECK(test, chan_watch_bench_answer(&done_event));
    call = chan_watch_audit_start_after(test, 600);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_LIMITED, CHANNELS_CHECK_NONE);
    done_event.retry_after_s = 0;
    CHECK(test, chan_watch_bench_answer(&done_event));
    CHECK_EQ_U64(test, chan_watch_of_channel(chan_watch_bench_book(), 3).hold_s, 360);
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, view.absent_count, 1);
}

CTEST_SUITE("chan_watch_audit_outcome",
            {"error_outcome_clears_absent_count_and_waits_60",
             chan_watch_audit_t_error_outcome_clears_absent_count_and_waits_60},
            {"error_backoff_doubles_and_caps_at_900",
             chan_watch_audit_t_error_backoff_doubles_and_caps_at_900},
            {"unsure_between_absents_breaks_streak",
             chan_watch_audit_t_unsure_between_absents_breaks_streak},
            {"rate_limit_retry_after_zero_holds_360",
             chan_watch_audit_t_rate_limit_retry_after_zero_holds_360},
            {"rate_limit_retry_after_360_holds_360",
             chan_watch_audit_t_rate_limit_retry_after_360_holds_360},
            {"rate_limit_retry_after_7200_clamps_3600",
             chan_watch_audit_t_rate_limit_retry_after_7200_clamps_3600},
            {"queue_busy_attempts_zero_waits_five",
             chan_watch_audit_t_queue_busy_attempts_zero_waits_five},
            {"absent_count_16_saturates_on_absent",
             chan_watch_audit_t_absent_count_16_saturates_on_absent},
            {"error_count_255_saturates", chan_watch_audit_t_error_count_255_saturates},
            {"rate_limit_preserves_absent_count_one",
             chan_watch_audit_t_rate_limit_preserves_absent_count_one})
