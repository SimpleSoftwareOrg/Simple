#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"

static bool chan_watch_audit_answer_setup_live(uint32_t pub_num) {
    if (!chan_watch_bench_open()) return false;
    if (!chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING)) return false;
    return chan_watch_bench_pub_live(pub_num, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "ext");
}

static uint32_t chan_watch_audit_answer_start_after(ctest_t *test, uint32_t wait_s) {
    outcall_want want;
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(wait_s - 1));
    CHECK(test, chan_watch_bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    return want.call;
}

static void chan_watch_audit_t_answer_not_watched_publication_ignored(ctest_t *test) {
    static chan_watch_book before;
    outcall_done done_event;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    chan_watch_audit_snapshot(&before);
    done_event = chan_watch_bench_make_done(555, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_PRESENT);
    CHECK(test, chan_watch_bench_answer(&done_event));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_answer_for_gone_publication_ignored(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    static chan_watch_book before;
    outcall_done done_event;
    chan_watch_pub_view view;
    uint32_t call;
    CHECK(test, chan_watch_audit_answer_setup_live(94));
    chan_watch_bench_make_id(pub_id, 94);
    call = chan_watch_audit_answer_start_after(test, 600);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_ABSENT);
    CHECK(test, chan_watch_bench_answer(&done_event));
    call = chan_watch_audit_answer_start_after(test, 600);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_ABSENT);
    CHECK(test, chan_watch_bench_answer(&done_event));
    chan_watch_audit_snapshot(&before);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_PRESENT);
    CHECK(test, chan_watch_bench_answer(&done_event));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_GONE);
}

static void chan_watch_audit_t_answer_on_unwatchable_channel_ignored(ctest_t *test) {
    chan_watch_unwatched_entry list[4];
    static chan_watch_book before;
    outcall_done done_event;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(1, 1, EDITORIAL_MODE_API, EDITORIAL_CLASS_RECORD_ONLY));
    CHECK(test, chan_watch_bench_pub_live(95, 1, CHAN_WATCH_BENCH_BASE_TIME_S, "bot95"));
    chan_watch_audit_snapshot(&before);
    done_event = chan_watch_bench_make_done(400, 1, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_PRESENT);
    CHECK(test, chan_watch_bench_answer(&done_event));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
    CHECK_EQ_U64(test, chan_watch_unwatched_list(chan_watch_bench_book(), 1, list, 4), 1);
}

static void chan_watch_audit_t_answer_call_zero_refused(ctest_t *test) {
    static chan_watch_book before;
    outcall_done done_event;
    CHECK(test, chan_watch_audit_answer_setup_live(96));
    chan_watch_audit_answer_start_after(test, 600);
    chan_watch_audit_snapshot(&before);
    done_event = chan_watch_bench_make_done(0, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_PRESENT);
    CHECK(test, chan_watch_bench_answer(&done_event));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_answer_service_zero_refused(ctest_t *test) {
    static chan_watch_book before;
    outcall_done done_event;
    uint32_t call;
    CHECK(test, chan_watch_audit_answer_setup_live(97));
    call = chan_watch_audit_answer_start_after(test, 600);
    chan_watch_audit_snapshot(&before);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_PRESENT);
    done_event.service = 0;
    CHECK(test, chan_watch_bench_answer(&done_event));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_answer_service_nine_refused(ctest_t *test) {
    static chan_watch_book before;
    outcall_done done_event;
    uint32_t call;
    CHECK(test, chan_watch_audit_answer_setup_live(98));
    call = chan_watch_audit_answer_start_after(test, 600);
    chan_watch_audit_snapshot(&before);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_PRESENT);
    done_event.service = 9;
    CHECK(test, chan_watch_bench_answer(&done_event));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_answer_operation_not_check_refused(ctest_t *test) {
    static chan_watch_book before;
    outcall_done done_event;
    uint32_t call;
    CHECK(test, chan_watch_audit_answer_setup_live(99));
    call = chan_watch_audit_answer_start_after(test, 600);
    chan_watch_audit_snapshot(&before);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_PRESENT);
    done_event.operation = CHANNELS_OP_SEND;
    CHECK(test, chan_watch_bench_answer(&done_event));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_answer_call_mismatch_refused(ctest_t *test) {
    static chan_watch_book before;
    outcall_done done_event;
    uint32_t call;
    CHECK(test, chan_watch_audit_answer_setup_live(100));
    call = chan_watch_audit_answer_start_after(test, 600);
    chan_watch_audit_snapshot(&before);
    done_event = chan_watch_bench_make_done(call + 1, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_PRESENT);
    CHECK(test, chan_watch_bench_answer(&done_event));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_answer_service_mismatch_refused(ctest_t *test) {
    static chan_watch_book before;
    outcall_done done_event;
    uint32_t call;
    CHECK(test, chan_watch_audit_answer_setup_live(101));
    call = chan_watch_audit_answer_start_after(test, 600);
    chan_watch_audit_snapshot(&before);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_PRESENT);
    done_event.service = 4;
    CHECK(test, chan_watch_bench_answer(&done_event));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_another_service_ends_the_wait_for_the_old_answer(ctest_t *test) {
    static chan_watch_book before;
    outcall_done done_event;
    outcall_want want;
    uint32_t call;
    CHECK(test, chan_watch_audit_answer_setup_live(103));
    call = chan_watch_audit_answer_start_after(test, 600);
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK_EQ_U64(test, chan_watch_of_channel(chan_watch_bench_book(), 3).watch_flying, 1);
    CHECK(test, chan_watch_bench_add_channel(3, 4, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK_EQ_U64(test, chan_watch_of_channel(chan_watch_bench_book(), 3).watch_flying, 0);
    chan_watch_audit_snapshot(&before);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_ABSENT);
    CHECK(test, chan_watch_bench_answer(&done_event));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_bench_tick(CHAN_WATCH_DEFAULT_REPEAT_S));
    CHECK(test, chan_watch_bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.service, 4);
}

static void chan_watch_audit_t_done_remote_id_over_max_clamped_36(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    outcall_done done_event;
    channels_done_arg arg;
    channels_confirmed confirmed;
    char tail[48];
    chan_watch_tail_buf buf = {.fixed = &confirmed, .fixed_len = sizeof confirmed, .tail = tail,
                               .tail_cap = sizeof tail};
    uint32_t call;
    CHECK(test, chan_watch_audit_answer_setup_live(102));
    chan_watch_bench_make_id(pub_id, 102);
    call = chan_watch_audit_answer_start_after(test, 600);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_PRESENT);
    memset(&arg, 0, sizeof arg);
    arg.flags = CHANNELS_DONE_FLAG_EXCHANGED;
    arg.check_verdict = CHANNELS_CHECK_PRESENT;
    arg.remote_id_bytes = 200;
    memset(arg.remote_id, 'r', sizeof arg.remote_id);
    memcpy(done_event.done_arg, &arg, sizeof arg);
    CHECK(test, chan_watch_bench_answer(&done_event));
    CHECK(test, chan_watch_bench_find_output_tail(CHANNELS_CONFIRMED, 0, &buf));
    CHECK_EQ_U64(test, confirmed.remote_id_bytes, 36);
    CHECK_EQ_U64(test, tail[36], 0);
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), pub_id).state, CHAN_WATCH_STATE_CONFIRMED);
}

static void chan_watch_audit_t_alert_http_status_600_clamped_zero(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    outcall_done done_event;
    channels_done_arg arg;
    channels_alert alert;
    uint32_t call;
    CHECK(test, chan_watch_audit_answer_setup_live(103));
    chan_watch_bench_make_id(pub_id, 103);
    call = chan_watch_audit_answer_start_after(test, 600);
    done_event = chan_watch_bench_make_done(call, 3, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_REJECTED_AFTER);
    done_event.http_status = 600;
    memset(&arg, 0, sizeof arg);
    arg.flags = CHANNELS_DONE_FLAG_EXCHANGED;
    arg.check_verdict = CHANNELS_CHECK_REJECTED_AFTER;
    arg.error_code = 321;
    memcpy(done_event.done_arg, &arg, sizeof arg);
    CHECK(test, chan_watch_bench_answer(&done_event));
    CHECK(test, chan_watch_bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.http_status, 0);
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), pub_id).state,
                 CHAN_WATCH_STATE_REJECTED_AFTER);
}

CTEST_SUITE("chan_watch_audit_answer",
            {"answer_not_watched_publication_ignored",
             chan_watch_audit_t_answer_not_watched_publication_ignored},
            {"answer_for_gone_publication_ignored",
             chan_watch_audit_t_answer_for_gone_publication_ignored},
            {"answer_on_unwatchable_channel_ignored",
             chan_watch_audit_t_answer_on_unwatchable_channel_ignored},
            {"answer_call_zero_refused", chan_watch_audit_t_answer_call_zero_refused},
            {"answer_service_zero_refused", chan_watch_audit_t_answer_service_zero_refused},
            {"answer_service_nine_refused", chan_watch_audit_t_answer_service_nine_refused},
            {"answer_operation_not_check_refused",
             chan_watch_audit_t_answer_operation_not_check_refused},
            {"answer_call_mismatch_refused", chan_watch_audit_t_answer_call_mismatch_refused},
            {"another_service_ends_the_wait_for_the_old_answer", chan_watch_audit_t_another_service_ends_the_wait_for_the_old_answer},
            {"answer_service_mismatch_refused", chan_watch_audit_t_answer_service_mismatch_refused},
            {"done_remote_id_over_max_clamped_36",
             chan_watch_audit_t_done_remote_id_over_max_clamped_36},
            {"alert_http_status_600_clamped_zero",
             chan_watch_audit_t_alert_http_status_600_clamped_zero})
