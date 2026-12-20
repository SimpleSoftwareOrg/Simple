#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"

static uint32_t next_rand(uint32_t *state) {
    uint32_t value = *state;
    value ^= value << 13;
    value ^= value >> 17;
    value ^= value << 5;
    *state = value;
    return value;
}

static void assert_only_check_emitted(ctest_t *test) {
    uint32_t total = chan_watch_bench_out_count();
    ev_head head;
    const unsigned char *payload;
    outcall_want want;
    channels_watch_started started;
    for (uint32_t index = 0; index < total; index++) {
        CHECK(test, chan_watch_bench_output_at(index, &head, &payload));
        if (head.kind == CHANNELS_OUTCALL_WANT) {
            memcpy(&want, payload, sizeof want);
            CHECK_EQ_U64(test, want.operation, 4);
        } else if (head.kind == CHANNELS_WATCH_STARTED) {
            memcpy(&started, payload, sizeof started);
            CHECK_EQ_U64(test, started.operation, 4);
        }
    }
}

static void t_unwatched_channels_listed_and_never_called(ctest_t *test) {
    chan_watch_unwatched_entry list[4];
    chan_watch_pub_view view;
    chan_watch_channel_info info;
    uint8_t pub_id[CHANNELS_ID_BYTES];
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(1, 1, EDITORIAL_MODE_API, EDITORIAL_CLASS_RECORD_ONLY));
    CHECK(test, chan_watch_bench_add_channel(6, 0, EDITORIAL_MODE_MANUAL, EDITORIAL_CLASS_MANUAL));
    CHECK(test, chan_watch_bench_pub_live(20, 1, CHAN_WATCH_BENCH_BASE_TIME_S, "bot20"));
    CHECK(test, chan_watch_bench_pub_live(21, 6, CHAN_WATCH_BENCH_BASE_TIME_S, "man21"));
    CHECK_EQ_U64(test, chan_watch_unwatched_list(chan_watch_bench_book(), 0, list, 4), 2);
    CHECK_EQ_U64(test, list[0].reason, EDITORIAL_CLASS_RECORD_ONLY);
    CHECK_EQ_U64(test, list[1].reason, EDITORIAL_CLASS_MANUAL);
    chan_watch_bench_make_id(pub_id, 20);
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_UNWATCHED);
    CHECK_EQ_U64(test, view.unwatched_reason, EDITORIAL_CLASS_RECORD_ONLY);
    info = chan_watch_of_channel(chan_watch_bench_book(), 1);
    CHECK_EQ_U64(test, info.watchable, 0);
    CHECK_EQ_U64(test, info.unwatched, 1);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(3600));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void t_restart_with_check_in_flight_asks_again_never_gone(ctest_t *test) {
    uint8_t pub_id[CHANNELS_ID_BYTES];
    outcall_want want;
    chan_watch_pub_view view;
    chan_watch_bench_make_id(pub_id, 30);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(30, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "rst30"));
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(600));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
    CHECK(test, chan_watch_bench_start(2));
    view = chan_watch_of_pub(chan_watch_bench_book(), pub_id);
    CHECK_EQ_U64(test, view.state, CHAN_WATCH_STATE_WAITING);
    CHECK_EQ_U64(test, view.flying, 0);
    CHECK_EQ_U64(test, view.absent_count, 0);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_GONE), 0);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_ALERT), 0);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 1);
    CHECK(test, chan_watch_bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    CHECK_EQ_U64(test, want.operation, 4);
}

static void t_failed_and_withdrawn_stop_watching(ctest_t *test) {
    uint8_t id_failed[CHANNELS_ID_BYTES];
    uint8_t id_withdrawn[CHANNELS_ID_BYTES];
    chan_watch_bench_make_id(id_failed, 40);
    chan_watch_bench_make_id(id_withdrawn, 41);
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(40, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "f40"));
    CHECK(test, chan_watch_bench_pub_due(41, 401, 1, 3));
    CHECK(test, chan_watch_bench_pub_live(41, 3, CHAN_WATCH_BENCH_BASE_TIME_S, "w41"));
    CHECK(test, chan_watch_bench_pub_failed(40, 3));
    CHECK(test, chan_watch_bench_post_withdrawn(401, 1));
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), id_failed).state, CHAN_WATCH_STATE_NONE);
    CHECK_EQ_U64(test, chan_watch_of_pub(chan_watch_bench_book(), id_withdrawn).state, CHAN_WATCH_STATE_NONE);
    CHECK(test, chan_watch_bench_tick(600));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT), 0);
}

static void run_random_tick(ctest_t *test, uint32_t *seed) {
    outcall_want want;
    outcall_done done;
    CHECK(test, chan_watch_bench_tick(next_rand(seed) % 700));
    assert_only_check_emitted(test);
    if (chan_watch_bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want)) {
        uint8_t verdict = (uint8_t)((next_rand(seed) % 4) + 1);
        done = chan_watch_bench_make_done(want.call, (uint8_t)want.service, OUTCALL_OUTCOME_OK, verdict);
        CHECK(test, chan_watch_bench_answer(&done));
    }
}

static void run_random_step(ctest_t *test, uint32_t *seed, uint32_t step) {
    uint32_t pick = next_rand(seed) % 5;
    if (pick == 0) {
        CHECK(test, chan_watch_bench_pub_live(100 + step, (uint8_t)((step % 2) + 3), chan_watch_bench_time_s(), "rnd"));
    } else if (pick == 1) {
        run_random_tick(test, seed);
    } else if (pick == 2) {
        CHECK(test, chan_watch_bench_start(step + 2));
    } else if (pick == 3) {
        CHECK(test, chan_watch_bench_pub_live(500 + step, 1, chan_watch_bench_time_s(), "bot"));
    } else {
        CHECK(test, chan_watch_bench_tick(10));
        assert_only_check_emitted(test);
    }
}

static void t_long_random_sequence_never_emits_non_check_operation(ctest_t *test) {
    uint32_t seed = 0x12345678u;
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(3, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_add_channel(4, 4, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_add_channel(1, 1, EDITORIAL_MODE_API, EDITORIAL_CLASS_RECORD_ONLY));
    for (uint32_t step = 0; step < 120; step++) {
        run_random_step(test, &seed, step);
    }
    CHECK_EQ_U64(test, chan_watch_of_channel(chan_watch_bench_book(), 1).watchable, 0);
}

CTEST_SUITE("chan_watch_safety",
            {"unwatched_channels_listed_and_never_called", t_unwatched_channels_listed_and_never_called},
            {"restart_with_check_in_flight_asks_again_never_gone",
             t_restart_with_check_in_flight_asks_again_never_gone},
            {"failed_and_withdrawn_stop_watching", t_failed_and_withdrawn_stop_watching},
            {"long_random_sequence_never_emits_non_check_operation",
             t_long_random_sequence_never_emits_non_check_operation})
