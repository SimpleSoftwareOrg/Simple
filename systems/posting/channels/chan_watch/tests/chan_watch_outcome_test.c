#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"

static uint32_t start_one_check(ctest_t *test) {
    outcall_want want;
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(600));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
    CHECK(test, chan_watch_bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    return want.call;
}

static void assert_gone_with_one_alert(ctest_t *test, const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    channels_gone gone;
    channels_alert alert;
    chan_watch_pub_view view;
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_GONE), 1);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_ALERT), 1);
    CHECK(test, chan_watch_bench_find_output(CHANNELS_GONE, 0, &gone, sizeof gone));
    CHECK_EQ_U64(test, gone.absent_count, 2);
    CHECK_EQ_U64(test, gone.channel, 3);
    CHECK(test, chan_watch_bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, 5);
    CHECK_EQ_U64(test, alert.stopped, 0);
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_GONE);
    CHECK_EQ_U64(test, view.alert_sent, 1);
    CHECK(test, chan_watch_bench_tick(600));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void t_present_confirms_with_time_and_remote_id(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    outcall_done done;
    channels_confirmed confirmed;
    char tail[16];
    chan_watch_tail_buf buf = {.fixed = &confirmed, .fixed_len = sizeof confirmed, .tail = tail, .tail_cap = sizeof tail};
    chan_watch_pub_view view;
    uint32_t call;
    chan_watch_bench_make_id(pub_id, 10);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(10, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "ext10"));
    call = start_one_check(test);
    done = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_PRESENT);
    CHECK(test, chan_watch_bench_answer(&done));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_CONFIRMED), 1);
    CHECK(test, chan_watch_bench_find_output_tail(CHANNELS_CONFIRMED, 0, &buf));
    CHECK_EQ_I64(test, confirmed.confirmed_utc, chan_watch_bench_time_s());
    CHECK_EQ_U64(test, confirmed.remote_id_bytes, 5);
    CHECK_EQ_STR(test, tail, "ext10");
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_CONFIRMED);
    CHECK_EQ_I64(test, view.confirmed_utc, chan_watch_bench_time_s());
}

static void t_gone_only_after_two_clean_absents_with_one_alert(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    outcall_done done;
    chan_watch_pub_view view;
    uint32_t call;
    chan_watch_bench_make_id(pub_id, 11);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(11, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "ext11"));
    call = start_one_check(test);
    done = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_ABSENT);
    CHECK(test, chan_watch_bench_answer(&done));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_GONE), 0);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_ALERT), 0);
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, view.absent_count, 1);
    call = start_one_check(test);
    done = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_ABSENT);
    CHECK(test, chan_watch_bench_answer(&done));
    assert_gone_with_one_alert(test, pub_id);
}

static void t_present_resets_absent_streak(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    outcall_done done;
    chan_watch_pub_view view;
    uint32_t call;
    chan_watch_bench_make_id(pub_id, 12);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(12, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "ext12"));
    call = start_one_check(test);
    done = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_ABSENT);
    CHECK(test, chan_watch_bench_answer(&done));
    call = start_one_check(test);
    done = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_PRESENT);
    CHECK(test, chan_watch_bench_answer(&done));
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_CONFIRMED);
    CHECK_EQ_U64(test, view.absent_count, 0);
}

static void assert_rejected_after_outputs(ctest_t *test, const uint8_t pub_id[CHANNELS_ID_BYTES]) {
    channels_rejected_after rejected;
    channels_alert alert;
    chan_watch_pub_view view;
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_REJECTED_AFTER), 1);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_ALERT), 1);
    CHECK(test, chan_watch_bench_find_output(CHANNELS_REJECTED_AFTER, 0, &rejected, sizeof rejected));
    CHECK_EQ_U64(test, rejected.error_code, 4201);
    CHECK(test, chan_watch_bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, 6);
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_REJECTED_AFTER);
    CHECK_EQ_U64(test, view.alert_sent, 1);
    CHECK(test, chan_watch_bench_tick(600));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void t_rejected_after_sets_state_and_emits_one_alert(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    outcall_done done;
    channels_done_arg arg;
    uint32_t call;
    chan_watch_bench_make_id(pub_id, 13);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(13, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "ext13"));
    call = start_one_check(test);
    done = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_REJECTED_AFTER);
    memset(&arg, 0, sizeof arg);
    arg.flags = CHANNELS_DONE_FLAG_EXCHANGED;
    arg.check_verdict = CHANNELS_CHECK_REJECTED_AFTER;
    arg.error_code = 4201;
    memcpy(done.done_arg, &arg, sizeof arg);
    CHECK(test, chan_watch_bench_answer(&done));
    assert_rejected_after_outputs(test, pub_id);
}

static void t_unsure_reschedules_without_changing_state(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    outcall_done done;
    chan_watch_pub_view view;
    uint32_t call;
    chan_watch_bench_make_id(pub_id, 14);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(14, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "ext14"));
    call = start_one_check(test);
    done = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_UNSURE);
    CHECK(test, chan_watch_bench_answer(&done));
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, view.absent_count, 0);
    CHECK_EQ_U64(test, view.next_check_s, 60);
}

static void t_rate_limit_holds_channel_like_reactor(ctest_t *test) {
    outcall_done done;
    chan_watch_channel_info info;
    uint32_t call;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(15, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "ext15"));
    call = start_one_check(test);
    done = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_LIMITED, CHANNELS_CHECK_NONE);
    done.retry_after_s = 120;
    CHECK(test, chan_watch_bench_answer(&done));
    info = chan_watch_of_channel(chan_watch_bench_book(), 3);
    CHECK_EQ_U64(test, info.hold_s, 360);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(358));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

static void t_a_hold_ends_with_the_service_that_asked_for_it(ctest_t *test) {
    outcall_done done;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(15, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "ext15"));
    done = chan_watch_bench_make_done(start_one_check(test), 3, OUTCALL_OUTCOME_LIMITED, CHANNELS_CHECK_NONE);
    CHECK(test, chan_watch_bench_answer(&done));
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK_EQ_U64(test, chan_watch_of_channel(chan_watch_bench_book(), 3).hold_s, 360);
    CHECK(test, chan_watch_bench_add_channel(3, 4, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK_EQ_U64(test, chan_watch_of_channel(chan_watch_bench_book(), 3).hold_s, 0);
}

static void t_a_locked_key_is_no_blind_look(ctest_t *test) {
    outcall_done done;
    uint32_t call;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(15, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "ext15"));
    call = start_one_check(test);
    done = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_KEY_LOCKED, CHANNELS_CHECK_NONE);
    CHECK(test, chan_watch_bench_answer(&done));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_ALERT), 0);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(CHAN_WATCH_KEY_WAIT_S - 2));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
}

CTEST_SUITE("chan_watch_outcome",
            {"a_hold_ends_with_the_service_that_asked_for_it", t_a_hold_ends_with_the_service_that_asked_for_it},
            {"a_locked_key_is_no_blind_look", t_a_locked_key_is_no_blind_look},
            {"present_confirms_with_time_and_remote_id", t_present_confirms_with_time_and_remote_id},
            {"gone_only_after_two_clean_absents_with_one_alert",
             t_gone_only_after_two_clean_absents_with_one_alert},
            {"present_resets_absent_streak", t_present_resets_absent_streak},
            {"rejected_after_sets_state_and_emits_one_alert",
             t_rejected_after_sets_state_and_emits_one_alert},
            {"unsure_reschedules_without_changing_state", t_unsure_reschedules_without_changing_state},
            {"rate_limit_holds_channel_like_reactor", t_rate_limit_holds_channel_like_reactor})
