#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"

static channels_confirmed chan_watch_audit_make_confirmed(uint32_t pub_num, uint8_t channel,
                                                          uint16_t remote_bytes) {
    channels_confirmed event;
    memset(&event, 0, sizeof event);
    chan_watch_bench_make_id(event.pub_id, pub_num);
    event.confirmed_utc = CHAN_WATCH_BENCH_BASE_TIME_S + 10;
    event.remote_id_bytes = remote_bytes;
    event.channel = channel;
    event.step = CHANNELS_STEP_SINGLE;
    return event;
}

static channels_gone chan_watch_audit_make_gone(uint32_t pub_num, uint8_t channel, uint8_t absent_count) {
    channels_gone event;
    memset(&event, 0, sizeof event);
    chan_watch_bench_make_id(event.pub_id, pub_num);
    event.gone_utc = CHAN_WATCH_BENCH_BASE_TIME_S + 20;
    event.channel = channel;
    event.step = CHANNELS_STEP_SINGLE;
    event.absent_count = absent_count;
    return event;
}

static channels_rejected_after chan_watch_audit_make_rejected(uint32_t pub_num, uint8_t channel,
                                                              uint32_t error_code) {
    channels_rejected_after event;
    memset(&event, 0, sizeof event);
    chan_watch_bench_make_id(event.pub_id, pub_num);
    event.rejected_utc = CHAN_WATCH_BENCH_BASE_TIME_S + 30;
    event.error_code = error_code;
    event.channel = channel;
    event.step = CHANNELS_STEP_SINGLE;
    return event;
}

static channels_alert chan_watch_audit_make_alert(uint32_t pub_num, uint8_t channel, uint8_t reason) {
    channels_alert event;
    memset(&event, 0, sizeof event);
    chan_watch_bench_make_id(event.pub_id, pub_num);
    event.channel = channel;
    event.reason = reason;
    return event;
}

static void chan_watch_audit_setup_feedback_live(ctest_t *test, uint32_t pub_num) {
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(pub_num, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x"));
}

static void chan_watch_audit_check_feedback_refused(ctest_t *test, uint16_t kind, const void *event) {
    static chan_watch_book before;
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_fold_event(kind, event, NULL, 0));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_confirmed_channel_zero_refused(ctest_t *test) {
    channels_confirmed event = chan_watch_audit_make_confirmed(400, 0, 0);
    chan_watch_audit_setup_feedback_live(test, 400);
    chan_watch_audit_check_feedback_refused(test, CHANNELS_CONFIRMED, &event);
}

static void chan_watch_audit_t_confirmed_channel_17_refused(ctest_t *test) {
    channels_confirmed event = chan_watch_audit_make_confirmed(401, 17, 0);
    chan_watch_audit_setup_feedback_live(test, 401);
    chan_watch_audit_check_feedback_refused(test, CHANNELS_CONFIRMED, &event);
}

static void chan_watch_audit_t_confirmed_unknown_pub_refused(ctest_t *test) {
    channels_confirmed event = chan_watch_audit_make_confirmed(999, 3, 0);
    chan_watch_audit_setup_feedback_live(test, 402);
    chan_watch_audit_check_feedback_refused(test, CHANNELS_CONFIRMED, &event);
}

static void chan_watch_audit_t_confirmed_zero_remote_id_keeps_previous(ctest_t *test) {
    channels_confirmed event = chan_watch_audit_make_confirmed(403, 3, 0);
    chan_watch_audit_setup_feedback_live(test, 403);
    CHECK(test, chan_watch_audit_fold_event(CHANNELS_CONFIRMED, &event, NULL, 0));
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].state, CHAN_WATCH_STATE_CONFIRMED);
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].remote_id_bytes, 1);
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].remote_id[0], 'x');
}

static void chan_watch_audit_t_gone_channel_zero_refused(ctest_t *test) {
    channels_gone event = chan_watch_audit_make_gone(410, 0, 2);
    chan_watch_audit_setup_feedback_live(test, 410);
    chan_watch_audit_check_feedback_refused(test, CHANNELS_GONE, &event);
}

static void chan_watch_audit_t_gone_channel_17_refused(ctest_t *test) {
    channels_gone event = chan_watch_audit_make_gone(411, 17, 2);
    chan_watch_audit_setup_feedback_live(test, 411);
    chan_watch_audit_check_feedback_refused(test, CHANNELS_GONE, &event);
}

static void chan_watch_audit_t_gone_unknown_pub_refused(ctest_t *test) {
    channels_gone event = chan_watch_audit_make_gone(999, 3, 2);
    chan_watch_audit_setup_feedback_live(test, 412);
    chan_watch_audit_check_feedback_refused(test, CHANNELS_GONE, &event);
}

static void chan_watch_audit_t_gone_absent_count_200_clamps_two(ctest_t *test) {
    channels_gone event = chan_watch_audit_make_gone(413, 3, 200);
    chan_watch_audit_setup_feedback_live(test, 413);
    CHECK(test, chan_watch_audit_fold_event(CHANNELS_GONE, &event, NULL, 0));
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].state, CHAN_WATCH_STATE_GONE);
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].absent_count, 2);
}

static void chan_watch_audit_t_rejected_channel_zero_refused(ctest_t *test) {
    channels_rejected_after event = chan_watch_audit_make_rejected(420, 0, 77);
    chan_watch_audit_setup_feedback_live(test, 420);
    chan_watch_audit_check_feedback_refused(test, CHANNELS_REJECTED_AFTER, &event);
}

static void chan_watch_audit_t_rejected_channel_17_refused(ctest_t *test) {
    channels_rejected_after event = chan_watch_audit_make_rejected(421, 17, 77);
    chan_watch_audit_setup_feedback_live(test, 421);
    chan_watch_audit_check_feedback_refused(test, CHANNELS_REJECTED_AFTER, &event);
}

static void chan_watch_audit_t_rejected_unknown_pub_refused(ctest_t *test) {
    channels_rejected_after event = chan_watch_audit_make_rejected(999, 3, 77);
    chan_watch_audit_setup_feedback_live(test, 422);
    chan_watch_audit_check_feedback_refused(test, CHANNELS_REJECTED_AFTER, &event);
}

static void chan_watch_audit_t_alert_channel_zero_refused(ctest_t *test) {
    channels_alert event = chan_watch_audit_make_alert(430, 0, CHANNELS_ALERT_POST_GONE);
    chan_watch_audit_setup_feedback_live(test, 430);
    chan_watch_audit_check_feedback_refused(test, CHANNELS_ALERT, &event);
}

static void chan_watch_audit_t_alert_channel_17_refused(ctest_t *test) {
    channels_alert event = chan_watch_audit_make_alert(431, 17, CHANNELS_ALERT_POST_GONE);
    chan_watch_audit_setup_feedback_live(test, 431);
    chan_watch_audit_check_feedback_refused(test, CHANNELS_ALERT, &event);
}

static void chan_watch_audit_t_alert_reason_not_gone_or_rejected_refused(ctest_t *test) {
    channels_alert event = chan_watch_audit_make_alert(432, 3, CHANNELS_ALERT_AUTH_EXPIRED);
    chan_watch_audit_setup_feedback_live(test, 432);
    chan_watch_audit_check_feedback_refused(test, CHANNELS_ALERT, &event);
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].alert_sent, 0);
}

static void chan_watch_audit_t_alert_unknown_pub_refused(ctest_t *test) {
    channels_alert event = chan_watch_audit_make_alert(999, 3, CHANNELS_ALERT_POST_GONE);
    chan_watch_audit_setup_feedback_live(test, 433);
    chan_watch_audit_check_feedback_refused(test, CHANNELS_ALERT, &event);
}

CTEST_SUITE("chan_watch_audit_feedback",
            {"confirmed_channel_zero_refused", chan_watch_audit_t_confirmed_channel_zero_refused},
            {"confirmed_channel_17_refused", chan_watch_audit_t_confirmed_channel_17_refused},
            {"confirmed_unknown_pub_refused", chan_watch_audit_t_confirmed_unknown_pub_refused},
            {"confirmed_zero_remote_id_keeps_previous",
             chan_watch_audit_t_confirmed_zero_remote_id_keeps_previous},
            {"gone_channel_zero_refused", chan_watch_audit_t_gone_channel_zero_refused},
            {"gone_channel_17_refused", chan_watch_audit_t_gone_channel_17_refused},
            {"gone_unknown_pub_refused", chan_watch_audit_t_gone_unknown_pub_refused},
            {"gone_absent_count_200_clamps_two", chan_watch_audit_t_gone_absent_count_200_clamps_two},
            {"rejected_channel_zero_refused", chan_watch_audit_t_rejected_channel_zero_refused},
            {"rejected_channel_17_refused", chan_watch_audit_t_rejected_channel_17_refused},
            {"rejected_unknown_pub_refused", chan_watch_audit_t_rejected_unknown_pub_refused},
            {"alert_channel_zero_refused", chan_watch_audit_t_alert_channel_zero_refused},
            {"alert_channel_17_refused", chan_watch_audit_t_alert_channel_17_refused},
            {"alert_reason_not_gone_or_rejected_refused",
             chan_watch_audit_t_alert_reason_not_gone_or_rejected_refused},
            {"alert_unknown_pub_refused", chan_watch_audit_t_alert_unknown_pub_refused})
