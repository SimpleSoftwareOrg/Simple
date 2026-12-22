#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"

static void chan_watch_audit_t_of_pub_null_book_returns_zero(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    chan_watch_pub_view view;
    chan_watch_bench_make_id(pub_id, 1);
    view = chan_watch_of_pub(NULL, pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_NONE);
    CHECK_EQ_U64(test, view.channel, 0);
}

static void chan_watch_audit_t_of_pub_null_id_returns_zero(ctest_t *test) {
    chan_watch_pub_view view;
    CHECK(test, chan_watch_bench_open());
    view = chan_watch_of_pub(chan_watch_bench_book(), NULL);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_NONE);
    CHECK_EQ_U64(test, view.channel, 0);
}

static void chan_watch_audit_t_of_pub_unknown_id_returns_zero(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    chan_watch_pub_view view;
    chan_watch_bench_make_id(pub_id, 999);
    CHECK(test, chan_watch_bench_open());
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_NONE);
    CHECK_EQ_U64(test, view.next_check_s, 0);
}

static void chan_watch_audit_t_of_channel_null_book_defaults(ctest_t *test) {
    chan_watch_channel_info info = chan_watch_of_channel(NULL, 3);
    CHECK_EQ_U64(test, info.next_check_s, UINT32_MAX);
    CHECK_EQ_U64(test, info.watchable, 0);
    CHECK_EQ_U64(test, info.total_watched, 0);
}

static void chan_watch_audit_t_of_channel_zero_defaults(ctest_t *test) {
    chan_watch_channel_info info;
    CHECK(test, chan_watch_bench_open());
    info = chan_watch_of_channel(chan_watch_bench_book(), 0);
    CHECK_EQ_U64(test, info.next_check_s, UINT32_MAX);
    CHECK_EQ_U64(test, info.watchable, 0);
}

static void chan_watch_audit_t_of_channel_17_defaults(ctest_t *test) {
    chan_watch_channel_info info;
    CHECK(test, chan_watch_bench_open());
    info = chan_watch_of_channel(chan_watch_bench_book(), 17);
    CHECK_EQ_U64(test, info.next_check_s, UINT32_MAX);
    CHECK_EQ_U64(test, info.watchable, 0);
}

static void chan_watch_audit_t_unwatched_list_null_book_returns_zero(ctest_t *test) {
    chan_watch_unwatched_entry list[4];
    CHECK_EQ_U64(test, chan_watch_unwatched_list(NULL, 0, list, 4), 0);
}

static void chan_watch_audit_t_unwatched_list_channel_17_returns_zero(ctest_t *test) {
    chan_watch_unwatched_entry list[4];
    CHECK(test, chan_watch_bench_open());
    CHECK_EQ_U64(test, chan_watch_unwatched_list(chan_watch_bench_book(), 17, list, 4), 0);
}

static void chan_watch_audit_t_unwatched_list_cap_truncates_output(ctest_t *test) {
    chan_watch_unwatched_entry list[2];
    uint8_t first_id[CHANNELS_ID_BYTES];
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(1, 1, EDITORIAL_MODE_API, EDITORIAL_CLASS_RECORD_ONLY));
    CHECK(test, chan_watch_bench_pub_live(10, 1, CHAN_WATCH_BENCH_BASE_TIME_S, "x10"));
    CHECK(test, chan_watch_bench_pub_live(11, 1, CHAN_WATCH_BENCH_BASE_TIME_S, "x11"));
    memset(list, 0, sizeof list);
    list[1].channel = 99;
    chan_watch_bench_make_id(first_id, 10);
    CHECK_EQ_U64(test, chan_watch_unwatched_list(chan_watch_bench_book(), 1, list, 1), 2);
    CHECK_EQ_U64(test, memcmp(list[0].pub_id, first_id, CHANNELS_ID_BYTES) == 0, 1);
    CHECK_EQ_U64(test, list[1].channel, 99);
}

static void chan_watch_audit_t_need_null_book_is_zero(ctest_t *test) {
    clockwake_need need = chan_watch_need(NULL, 0);
    CHECK_EQ_U64(test, need.seconds, 0);
    CHECK(test, !need.data_time);
    (void)test;
}

static void chan_watch_audit_t_need_ready_unknown_time_is_60_data(ctest_t *test) {
    static chan_watch_book modified;
    clockwake_need need;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(20, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x20"));
    modified = *chan_watch_bench_book();
    modified.items[0].wait_s = 0;
    modified.items[0].fresh = 0;
    CHECK(test, chan_watch_bench_preset(&modified));
    need = chan_watch_need(chan_watch_bench_book(), INT64_MIN);
    CHECK_EQ_U64(test, need.seconds, 60);
    CHECK(test, need.data_time);
}

static void chan_watch_audit_t_need_ready_known_time_is_one(ctest_t *test) {
    static chan_watch_book modified;
    clockwake_need need;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(21, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "x21"));
    modified = *chan_watch_bench_book();
    modified.items[0].wait_s = 0;
    modified.items[0].fresh = 0;
    CHECK(test, chan_watch_bench_preset(&modified));
    need = chan_watch_need(chan_watch_bench_book(), (int64_t)CHAN_WATCH_BENCH_BASE_TIME_S * 1000000);
    CHECK_EQ_U64(test, need.seconds, 1);
    CHECK(test, !need.data_time);
}

CTEST_SUITE("chan_watch_audit_select",
            {"of_pub_null_book_returns_zero", chan_watch_audit_t_of_pub_null_book_returns_zero},
            {"of_pub_null_id_returns_zero", chan_watch_audit_t_of_pub_null_id_returns_zero},
            {"of_pub_unknown_id_returns_zero", chan_watch_audit_t_of_pub_unknown_id_returns_zero},
            {"of_channel_null_book_defaults", chan_watch_audit_t_of_channel_null_book_defaults},
            {"of_channel_zero_defaults", chan_watch_audit_t_of_channel_zero_defaults},
            {"of_channel_17_defaults", chan_watch_audit_t_of_channel_17_defaults},
            {"unwatched_list_null_book_returns_zero",
             chan_watch_audit_t_unwatched_list_null_book_returns_zero},
            {"unwatched_list_channel_17_returns_zero",
             chan_watch_audit_t_unwatched_list_channel_17_returns_zero},
            {"unwatched_list_cap_truncates_output",
             chan_watch_audit_t_unwatched_list_cap_truncates_output},
            {"need_null_book_is_zero", chan_watch_audit_t_need_null_book_is_zero},
            {"need_ready_unknown_time_is_60_data",
             chan_watch_audit_t_need_ready_unknown_time_is_60_data},
            {"need_ready_known_time_is_one", chan_watch_audit_t_need_ready_known_time_is_one})
