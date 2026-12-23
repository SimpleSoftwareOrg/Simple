#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"

enum {
    UNSEEN_PUB = 1,
    UNSEEN_CHANNEL = 3,
    UNSEEN_HOUR_S = 3600,
    UNSEEN_DAY_S = 86400
};

typedef struct unseen_row {
    uint32_t after_s;
    int64_t start_after_s;
    uint8_t outcome;
    uint8_t verdict;
    uint32_t alerts;
} unseen_row;

static void unseen_open(ctest_t *test, int64_t start_after_s) {
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(UNSEEN_CHANNEL, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    CHECK(test, chan_watch_bench_pub_live(UNSEEN_PUB, UNSEEN_CHANNEL, CHAN_WATCH_BENCH_BASE_TIME_S, "p1"));
    if (start_after_s != 0) chan_watch_bench_event_starts(UNSEEN_PUB, CHAN_WATCH_BENCH_BASE_TIME_S + start_after_s);
    CHECK(test, chan_watch_bench_tick(0));
}

static uint32_t unseen_look(ctest_t *test, uint32_t after_s, uint8_t outcome, uint8_t verdict) {
    channels_watch_started started = {0};
    outcall_done done;
    CHECK(test, chan_watch_bench_tick(after_s - 1u));
    CHECK(test, chan_watch_bench_find_output(CHANNELS_WATCH_STARTED, 0, &started, sizeof started));
    done = chan_watch_bench_make_done(started.call, 3, outcome, verdict);
    CHECK(test, chan_watch_bench_answer(&done));
    return chan_watch_bench_count_kind(CHANNELS_ALERT);
}

static void unseen_check(ctest_t *test, const unseen_row *row) {
    channels_alert alert = {0};
    uint8_t pub_id[CHANNELS_ID_BYTES];
    unseen_open(test, row->start_after_s);
    CHECK_EQ_U64(test, unseen_look(test, row->after_s, row->outcome, row->verdict), row->alerts);
    if (row->alerts == 0) return;
    chan_watch_bench_make_id(pub_id, UNSEEN_PUB);
    CHECK(test, chan_watch_bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, CHANNELS_ALERT_NOT_SEEN);
    CHECK_EQ_U64(test, alert.stopped, 0);
    CHECK(test, memcmp(alert.pub_id, pub_id, sizeof pub_id) == 0);
}

static void t_unseen_is_told_near_the_event_or_after_two_days(ctest_t *test) {
    static const unseen_row rows[11] = {
        {UNSEEN_HOUR_S - 60, 2 * UNSEEN_HOUR_S, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_UNSURE, 0},
        {UNSEEN_HOUR_S + 60, 2 * UNSEEN_HOUR_S, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_UNSURE, 1},
        {UNSEEN_HOUR_S + 60, 2 * UNSEEN_DAY_S, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_UNSURE, 0},
        {UNSEEN_DAY_S + 60, 2 * UNSEEN_DAY_S, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_UNSURE, 1},
        {2 * UNSEEN_HOUR_S, UNSEEN_HOUR_S, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_UNSURE, 0},
        {UNSEEN_DAY_S, 0, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_UNSURE, 0},
        {2 * UNSEEN_DAY_S - 60, 9 * UNSEEN_DAY_S, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_UNSURE, 0},
        {2 * UNSEEN_DAY_S + 60, 9 * UNSEEN_DAY_S, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_UNSURE, 1},
        {2 * UNSEEN_DAY_S + 60, 0, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_PRESENT, 0},
        {2 * UNSEEN_DAY_S + 60, 0, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_ABSENT, 0},
        {2 * UNSEEN_DAY_S + 60, 0, OUTCALL_OUTCOME_UNKNOWN, CHANNELS_CHECK_UNSURE, 0},
    };
    for (uint32_t index = 0; index < 11u; index++) unseen_check(test, &rows[index]);
}

static void t_unseen_is_told_once_also_after_a_restart(ctest_t *test) {
    unseen_open(test, 0);
    CHECK_EQ_U64(test, unseen_look(test, 2 * UNSEEN_DAY_S + 60, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_UNSURE), 1);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK_EQ_U64(test, unseen_look(test, UNSEEN_HOUR_S, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_UNSURE), 0);
    CHECK(test, chan_watch_bench_start(2));
    CHECK(test, chan_watch_bench_tick(0));
    CHECK_EQ_U64(test, unseen_look(test, UNSEEN_HOUR_S, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_UNSURE), 0);
}

static void t_unseen_is_not_told_for_a_post_seen_once(ctest_t *test) {
    unseen_open(test, 0);
    CHECK_EQ_U64(test, unseen_look(test, UNSEEN_HOUR_S, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_PRESENT), 0);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK_EQ_U64(test, unseen_look(test, 3 * UNSEEN_DAY_S, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_UNSURE), 0);
}

static void t_unseen_and_gone_are_both_told(ctest_t *test) {
    unseen_open(test, 0);
    CHECK_EQ_U64(test, unseen_look(test, 2 * UNSEEN_DAY_S + 60, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_UNSURE), 1);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK_EQ_U64(test, unseen_look(test, UNSEEN_HOUR_S, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_ABSENT), 0);
    CHECK(test, chan_watch_bench_tick(0));
    CHECK_EQ_U64(test, unseen_look(test, UNSEEN_HOUR_S, OUTCALL_OUTCOME_OK, CHANNELS_CHECK_ABSENT), 1);
}

static void t_unseen_a_channel_without_looks_never_tells(ctest_t *test) {
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(UNSEEN_CHANNEL, 1, EDITORIAL_MODE_API, 2));
    CHECK(test, chan_watch_bench_pub_live(UNSEEN_PUB, UNSEEN_CHANNEL, CHAN_WATCH_BENCH_BASE_TIME_S, "p1"));
    CHECK(test, chan_watch_bench_tick(0));
    CHECK(test, chan_watch_bench_tick(3 * UNSEEN_DAY_S));
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_WATCH_STARTED), 0);
    CHECK_EQ_U64(test, chan_watch_bench_count_kind(CHANNELS_ALERT), 0);
}

CTEST_SUITE("chan_watch_unseen",
            {"is_told_near_the_event_or_after_two_days", t_unseen_is_told_near_the_event_or_after_two_days},
            {"is_told_once_also_after_a_restart", t_unseen_is_told_once_also_after_a_restart},
            {"is_not_told_for_a_post_seen_once", t_unseen_is_not_told_for_a_post_seen_once},
            {"and_gone_are_both_told", t_unseen_and_gone_are_both_told},
            {"a_channel_without_looks_never_tells", t_unseen_a_channel_without_looks_never_tells})
