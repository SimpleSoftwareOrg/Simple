#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"

static channels_watch_until_set chan_watch_audit_make_until(uint32_t pub_num, int64_t until_utc, uint8_t channel) {
    channels_watch_until_set event;
    memset(&event, 0, sizeof event);
    chan_watch_bench_make_id(event.pub_id, pub_num);
    event.until_utc = until_utc;
    event.channel = channel;
    return event;
}

static channels_watch_started chan_watch_audit_make_watch_started(uint32_t pub_num, uint32_t call,
                                                                  uint8_t channel, uint8_t service) {
    channels_watch_started event;
    memset(&event, 0, sizeof event);
    chan_watch_bench_make_id(event.pub_id, pub_num);
    event.call = call;
    event.operation = CHANNELS_OP_CHECK;
    event.channel = channel;
    event.service = service;
    event.step = CHANNELS_STEP_SINGLE;
    return event;
}

static editorial_pub_due chan_watch_audit_make_due(uint32_t pub_num, uint32_t post_num, uint32_t revision,
                                                   uint8_t channel) {
    editorial_pub_due event;
    memset(&event, 0, sizeof event);
    chan_watch_bench_make_id(event.pub_id, pub_num);
    chan_watch_bench_make_id(event.post_id, post_num);
    event.revision = revision;
    event.channel = channel;
    event.mode = EDITORIAL_MODE_API;
    return event;
}

static channels_started chan_watch_audit_make_started(uint32_t call, uint8_t channel, uint8_t service) {
    channels_started event;
    memset(&event, 0, sizeof event);
    event.call = call;
    event.operation = CHANNELS_OP_SEND;
    event.attempt = 1;
    event.channel = channel;
    event.service = service;
    return event;
}

static channels_ended chan_watch_audit_make_ended(uint32_t call, uint8_t channel) {
    channels_ended event;
    memset(&event, 0, sizeof event);
    event.call = call;
    event.operation = CHANNELS_OP_SEND;
    event.attempt = 1;
    event.channel = channel;
    event.result = CHANNELS_RESULT_LIVE;
    return event;
}

static void chan_watch_audit_check_events_refused(ctest_t *test, uint16_t kind, const void *fixed) {
    static chan_watch_book before;
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_fold_event(kind, fixed, NULL, 0));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_until_set_channel_zero_refused(ctest_t *test) {
    channels_watch_until_set event = chan_watch_audit_make_until(310, CHAN_WATCH_BENCH_BASE_TIME_S + 300, 0);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(310, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x310"));
    chan_watch_audit_check_events_refused(test, CHANNELS_WATCH_UNTIL_SET, &event);
}

static void chan_watch_audit_t_until_set_channel_17_refused(ctest_t *test) {
    channels_watch_until_set event = chan_watch_audit_make_until(311, CHAN_WATCH_BENCH_BASE_TIME_S + 300, 17);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(311, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x311"));
    chan_watch_audit_check_events_refused(test, CHANNELS_WATCH_UNTIL_SET, &event);
}

static void chan_watch_audit_t_until_set_zero_refused(ctest_t *test) {
    channels_watch_until_set event = chan_watch_audit_make_until(312, 0, 3);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(312, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x312"));
    chan_watch_audit_check_events_refused(test, CHANNELS_WATCH_UNTIL_SET, &event);
}

static void chan_watch_audit_t_until_set_negative_refused(ctest_t *test) {
    channels_watch_until_set event = chan_watch_audit_make_until(313, -1, 3);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(313, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x313"));
    chan_watch_audit_check_events_refused(test, CHANNELS_WATCH_UNTIL_SET, &event);
}

static void chan_watch_audit_t_pub_due_channel_zero_refused(ctest_t *test) {
    editorial_pub_due event = chan_watch_audit_make_due(320, 3201, 1, 0);
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_events_refused(test, CHAN_WATCH_BENCH_PUB_DUE_KIND, &event);
}

static void chan_watch_audit_t_pub_due_channel_17_refused(ctest_t *test) {
    editorial_pub_due event = chan_watch_audit_make_due(321, 3211, 1, 17);
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_events_refused(test, CHAN_WATCH_BENCH_PUB_DUE_KIND, &event);
}

static void chan_watch_audit_t_watch_started_channel_zero_refused(ctest_t *test) {
    channels_watch_started event = chan_watch_audit_make_watch_started(330, 5, 0, 3);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(330, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x330"));
    chan_watch_audit_check_events_refused(test, CHANNELS_WATCH_STARTED, &event);
}

static void chan_watch_audit_t_watch_started_channel_17_refused(ctest_t *test) {
    channels_watch_started event = chan_watch_audit_make_watch_started(331, 5, 17, 3);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(331, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x331"));
    chan_watch_audit_check_events_refused(test, CHANNELS_WATCH_STARTED, &event);
}

static void chan_watch_audit_t_watch_started_operation_not_check_refused(ctest_t *test) {
    channels_watch_started event = chan_watch_audit_make_watch_started(332, 5, 3, 3);
    event.operation = CHANNELS_OP_SEND;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(332, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x332"));
    chan_watch_audit_check_events_refused(test, CHANNELS_WATCH_STARTED, &event);
}

static void chan_watch_audit_t_watch_started_call_zero_refused(ctest_t *test) {
    channels_watch_started event = chan_watch_audit_make_watch_started(333, 0, 3, 3);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(333, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x333"));
    chan_watch_audit_check_events_refused(test, CHANNELS_WATCH_STARTED, &event);
}

static void chan_watch_audit_t_watch_started_service_zero_refused(ctest_t *test) {
    channels_watch_started event = chan_watch_audit_make_watch_started(334, 5, 3, 0);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(334, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x334"));
    chan_watch_audit_check_events_refused(test, CHANNELS_WATCH_STARTED, &event);
}

static void chan_watch_audit_t_watch_started_service_nine_refused(ctest_t *test) {
    channels_watch_started event = chan_watch_audit_make_watch_started(335, 5, 3, 9);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(335, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x335"));
    chan_watch_audit_check_events_refused(test, CHANNELS_WATCH_STARTED, &event);
}

static void chan_watch_audit_t_watch_started_unknown_pub_refused(ctest_t *test) {
    channels_watch_started event = chan_watch_audit_make_watch_started(999, 5, 3, 3);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    chan_watch_audit_check_events_refused(test, CHANNELS_WATCH_STARTED, &event);
}

static void chan_watch_audit_t_watch_started_marks_publication_flying(ctest_t *test) {
    channels_watch_started event = chan_watch_audit_make_watch_started(336, 9, 3, 3);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(336, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x336"));
    CHECK(test, chan_watch_audit_fold_event(CHANNELS_WATCH_STARTED, &event, NULL, 0));
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].flying, 1);
    CHECK_EQ_U64(test, chan_watch_bench_book()->items[0].call, 9);
}

static void chan_watch_audit_t_channels_started_channel_zero_refused(ctest_t *test) {
    channels_started event = chan_watch_audit_make_started(1, 0, 3);
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_events_refused(test, CHANNELS_STARTED, &event);
}

static void chan_watch_audit_t_channels_started_channel_17_refused(ctest_t *test) {
    channels_started event = chan_watch_audit_make_started(1, 17, 3);
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_events_refused(test, CHANNELS_STARTED, &event);
}

static void chan_watch_audit_t_channels_ended_channel_zero_refused(ctest_t *test) {
    channels_ended event = chan_watch_audit_make_ended(1, 0);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_reactor_start(400, 1, 3, 3));
    chan_watch_audit_check_events_refused(test, CHANNELS_ENDED, &event);
}

static void chan_watch_audit_t_channels_ended_channel_17_refused(ctest_t *test) {
    channels_ended event = chan_watch_audit_make_ended(1, 17);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_reactor_start(400, 1, 3, 3));
    chan_watch_audit_check_events_refused(test, CHANNELS_ENDED, &event);
}

CTEST_SUITE("chan_watch_audit_events",
            {"until_set_channel_zero_refused", chan_watch_audit_t_until_set_channel_zero_refused},
            {"until_set_channel_17_refused", chan_watch_audit_t_until_set_channel_17_refused},
            {"until_set_zero_refused", chan_watch_audit_t_until_set_zero_refused},
            {"until_set_negative_refused", chan_watch_audit_t_until_set_negative_refused},
            {"pub_due_channel_zero_refused", chan_watch_audit_t_pub_due_channel_zero_refused},
            {"pub_due_channel_17_refused", chan_watch_audit_t_pub_due_channel_17_refused},
            {"watch_started_channel_zero_refused",
             chan_watch_audit_t_watch_started_channel_zero_refused},
            {"watch_started_channel_17_refused", chan_watch_audit_t_watch_started_channel_17_refused},
            {"watch_started_operation_not_check_refused",
             chan_watch_audit_t_watch_started_operation_not_check_refused},
            {"watch_started_call_zero_refused", chan_watch_audit_t_watch_started_call_zero_refused},
            {"watch_started_service_zero_refused",
             chan_watch_audit_t_watch_started_service_zero_refused},
            {"watch_started_service_nine_refused",
             chan_watch_audit_t_watch_started_service_nine_refused},
            {"watch_started_unknown_pub_refused",
             chan_watch_audit_t_watch_started_unknown_pub_refused},
            {"watch_started_marks_publication_flying",
             chan_watch_audit_t_watch_started_marks_publication_flying},
            {"channels_started_channel_zero_refused",
             chan_watch_audit_t_channels_started_channel_zero_refused},
            {"channels_started_channel_17_refused",
             chan_watch_audit_t_channels_started_channel_17_refused},
            {"channels_ended_channel_zero_refused",
             chan_watch_audit_t_channels_ended_channel_zero_refused},
            {"channels_ended_channel_17_refused",
             chan_watch_audit_t_channels_ended_channel_17_refused})
