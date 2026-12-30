#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"
#include "systems/posting/shared/posting_channel_mode/posting_channel_mode.h"

static editorial_channel_desc chan_watch_audit_make_desc(uint8_t channel, uint8_t mode, uint8_t outcome_class,
                                                         uint8_t service) {
    editorial_channel_desc desc;
    memset(&desc, 0, sizeof desc);
    desc.channel = channel;
    desc.mode = mode;
    desc.outcome_class = outcome_class;
    desc.service = service;
    desc.enabled = 1;
    desc.lang_count = 1;
    desc.langs[0] = 'e';
    desc.langs[1] = 'n';
    desc.name_bytes = 4;
    return desc;
}

static bool chan_watch_audit_step_desc(const editorial_channel_desc *desc) {
    unsigned char buffer[sizeof *desc + 4];
    memcpy(buffer, desc, sizeof *desc);
    memcpy(buffer + sizeof *desc, "chan", 4);
    return chan_watch_bench_step(CHAN_WATCH_BENCH_CHANNEL_DESC_KIND, buffer, sizeof buffer);
}

static bool chan_watch_audit_step_channel_set(uint8_t channel, uint8_t mode, uint8_t enabled) {
    editorial_channel_set event;
    unsigned char buffer[sizeof event + 4];
    memset(&event, 0, sizeof event);
    event.channel = channel;
    event.mode = mode;
    event.enabled = enabled;
    event.lang_count = 1;
    event.name_bytes = 4;
    memcpy(buffer, &event, sizeof event);
    memcpy(buffer + sizeof event, "chan", 4);
    return chan_watch_bench_step(CHAN_WATCH_BENCH_CHANNEL_SET_KIND, buffer, sizeof buffer);
}

static void chan_watch_audit_check_desc_refused(ctest_t *test, const editorial_channel_desc *desc) {
    static chan_watch_book before;
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_step_desc(desc));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_channel_desc_channel_zero_refused(ctest_t *test) {
    editorial_channel_desc desc = chan_watch_audit_make_desc(0, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING, 3);
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_desc_refused(test, &desc);
}

static void chan_watch_audit_t_channel_desc_channel_17_refused(ctest_t *test) {
    editorial_channel_desc desc = chan_watch_audit_make_desc(17, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING, 3);
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_desc_refused(test, &desc);
}

static void chan_watch_audit_t_channel_desc_channel_16_accepted(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    editorial_channel_desc desc = chan_watch_audit_make_desc(16, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING, 3);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_audit_step_desc(&desc));
    CHECK_EQ_U64(test, chan_watch_of_channel(chan_watch_bench_book(), 16).watchable, 1);
    CHECK_EQ_U64(test, chan_watch_bench_pub_live(160, 16, CHAN_WATCH_BENCH_BASE_TIME_S, "x160"), 1);
    chan_watch_bench_make_id(pub_id, 160);
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), pub_id).state, CHAN_WATCH_STATE_WAITING);
}

static void chan_watch_audit_t_channel_desc_mode_zero_refused(ctest_t *test) {
    editorial_channel_desc desc = chan_watch_audit_make_desc(3, 0, EDITORIAL_CLASS_LISTING, 3);
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_desc_refused(test, &desc);
}

static void chan_watch_audit_t_channel_desc_mode_four_refused(ctest_t *test) {
    editorial_channel_desc desc = chan_watch_audit_make_desc(3, 4, EDITORIAL_CLASS_LISTING, 3);
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_desc_refused(test, &desc);
}

static void chan_watch_audit_t_channel_desc_service_nine_refused(ctest_t *test) {
    editorial_channel_desc desc = chan_watch_audit_make_desc(3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING, 9);
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_desc_refused(test, &desc);
}

static void chan_watch_audit_t_channel_desc_outcome_class_five_refused(ctest_t *test) {
    editorial_channel_desc desc = chan_watch_audit_make_desc(3, EDITORIAL_MODE_API, 5, 3);
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_check_desc_refused(test, &desc);
}

static void chan_watch_audit_t_channel_desc_enabled_two_becomes_zero(ctest_t *test) {
    editorial_channel_desc desc = chan_watch_audit_make_desc(3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING, 3);
    desc.enabled = 2;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_audit_step_desc(&desc));
    CHECK_EQ_U64(test, chan_watch_bench_book()->channels[2].has_desc, 1);
    CHECK_EQ_U64(test, chan_watch_bench_book()->channels[2].enabled, 0);
    CHECK_EQ_U64(test, chan_watch_of_channel(chan_watch_bench_book(), 3).watchable, 0);
}

static void chan_watch_audit_t_channel_desc_desk_not_watchable(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    editorial_channel_desc desc = chan_watch_audit_make_desc(2, EDITORIAL_MODE_DESK, EDITORIAL_CLASS_DESK, 3);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_audit_step_desc(&desc));
    CHECK_EQ_U64(test, chan_watch_of_channel(chan_watch_bench_book(), 2).watchable, 0);
    CHECK(test, chan_watch_bench_pub_live(170, 2, CHAN_WATCH_BENCH_BASE_TIME_S, "x170"));
    chan_watch_bench_make_id(pub_id, 170);
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), pub_id).state, CHAN_WATCH_STATE_UNWATCHED);
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), pub_id).unwatched_reason, EDITORIAL_CLASS_DESK);
}

static void chan_watch_audit_t_channel_desc_service_zero_not_watchable(ctest_t *test) {
    editorial_channel_desc desc = chan_watch_audit_make_desc(2, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING, 0);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_audit_step_desc(&desc));
    CHECK_EQ_U64(test, chan_watch_of_channel(chan_watch_bench_book(), 2).watchable, 0);
}

static void chan_watch_audit_t_channel_desc_relabels_unwatched_reason(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    chan_watch_unwatched_entry list[4];
    editorial_channel_desc desc;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_pub_live(180, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x180"));
    chan_watch_bench_make_id(pub_id, 180);
    CHECK_EQ_U64(test, chan_watch_unwatched_list(chan_watch_bench_book(), 3, list, 4), 1);
    CHECK_EQ_U64(test, list[0].reason, CHAN_WATCH_REASON_NO_DESC);
    desc = chan_watch_audit_make_desc(3, EDITORIAL_MODE_API, EDITORIAL_CLASS_RECORD_ONLY, 3);
    CHECK(test, chan_watch_audit_step_desc(&desc));
    CHECK_EQ_U64(test, chan_watch_unwatched_list(chan_watch_bench_book(), 3, list, 4), 1);
    CHECK_EQ_U64(test, list[0].reason, EDITORIAL_CLASS_RECORD_ONLY);
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), pub_id).state, CHAN_WATCH_STATE_UNWATCHED);
}

static void chan_watch_audit_t_channel_set_channel_zero_refused(ctest_t *test) {
    static chan_watch_book before;
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_step_channel_set(0, EDITORIAL_MODE_API, 1));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_channel_set_channel_17_refused(ctest_t *test) {
    static chan_watch_book before;
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_step_channel_set(17, EDITORIAL_MODE_API, 1));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_channel_set_mode_zero_refused(ctest_t *test) {
    static chan_watch_book before;
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_step_channel_set(3, 0, 1));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_channel_set_mode_four_refused(ctest_t *test) {
    static chan_watch_book before;
    CHECK(test, chan_watch_bench_open());
    chan_watch_audit_snapshot(&before);
    CHECK(test, chan_watch_audit_step_channel_set(3, 4, 1));
    CHECK(test, chan_watch_audit_unchanged(&before));
    CHECK(test, chan_watch_audit_no_outputs());
}

static void chan_watch_audit_t_channel_set_enabled_two_becomes_zero(ctest_t *test) {
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_audit_step_channel_set(3, EDITORIAL_MODE_API, 2));
    CHECK_EQ_U64(test, chan_watch_bench_book()->channels[2].enabled, 0);
    CHECK_EQ_U64(test, posting_channel_mode_of(chan_watch_bench_book()->channels[2].mode_said), EDITORIAL_MODE_API);
}

CTEST_SUITE("chan_watch_audit_channel",
            {"channel_desc_channel_zero_refused", chan_watch_audit_t_channel_desc_channel_zero_refused},
            {"channel_desc_channel_17_refused", chan_watch_audit_t_channel_desc_channel_17_refused},
            {"channel_desc_channel_16_accepted", chan_watch_audit_t_channel_desc_channel_16_accepted},
            {"channel_desc_mode_zero_refused", chan_watch_audit_t_channel_desc_mode_zero_refused},
            {"channel_desc_mode_four_refused", chan_watch_audit_t_channel_desc_mode_four_refused},
            {"channel_desc_service_nine_refused", chan_watch_audit_t_channel_desc_service_nine_refused},
            {"channel_desc_outcome_class_five_refused",
             chan_watch_audit_t_channel_desc_outcome_class_five_refused},
            {"channel_desc_enabled_two_becomes_zero",
             chan_watch_audit_t_channel_desc_enabled_two_becomes_zero},
            {"channel_desc_desk_not_watchable", chan_watch_audit_t_channel_desc_desk_not_watchable},
            {"channel_desc_service_zero_not_watchable",
             chan_watch_audit_t_channel_desc_service_zero_not_watchable},
            {"channel_desc_relabels_unwatched_reason",
             chan_watch_audit_t_channel_desc_relabels_unwatched_reason},
            {"channel_set_channel_zero_refused", chan_watch_audit_t_channel_set_channel_zero_refused},
            {"channel_set_channel_17_refused", chan_watch_audit_t_channel_set_channel_17_refused},
            {"channel_set_mode_zero_refused", chan_watch_audit_t_channel_set_mode_zero_refused},
            {"channel_set_mode_four_refused", chan_watch_audit_t_channel_set_mode_four_refused},
            {"channel_set_enabled_two_becomes_zero",
             chan_watch_audit_t_channel_set_enabled_two_becomes_zero})
