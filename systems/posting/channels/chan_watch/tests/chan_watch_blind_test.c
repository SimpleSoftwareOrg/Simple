#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"

enum { BLIND_CHANNEL = 3, BLIND_FIRST = 21, BLIND_DAY_S = 86400, BLIND_HALF_DAY_S = 43200, BLIND_TICK_S = 900, BLIND_CLOSE_TICK_S = 300 };

typedef struct blind_day {
    uint32_t looks;
    uint32_t alerts;
    uint32_t told_at;
    uint32_t passed_s;
    uint8_t outcome;
    uint8_t verdict;
    uint8_t is_close;
    uint8_t reserved;
} blind_day;

static void blind_open(ctest_t *test, uint32_t posts) {
    CHECK(test, chan_watch_bench_open());
    CHECK(test, chan_watch_bench_add_channel(BLIND_CHANNEL, 3, EDITORIAL_MODE_API, EDITORIAL_CLASS_LISTING));
    for (uint32_t post = 0; post < posts; post++) {
        CHECK(test, chan_watch_bench_pub_live(BLIND_FIRST + post, BLIND_CHANNEL, CHAN_WATCH_BENCH_BASE_TIME_S, "name"));
    }
}

static void blind_check_alert(ctest_t *test) {
    channels_alert alert;
    uint8_t none[CHANNELS_ID_BYTES] = {0};
    CHECK(test, chan_watch_bench_find_output(CHANNELS_ALERT, 0, &alert, sizeof alert));
    CHECK_EQ_U64(test, alert.reason, CHANNELS_ALERT_LOOK_FAILED);
    CHECK_EQ_U64(test, alert.channel, BLIND_CHANNEL);
    CHECK_EQ_U64(test, alert.failure_count, CHAN_WATCH_BLIND_LOOKS);
    CHECK_EQ_U64(test, alert.http_status, 401);
    CHECK_EQ_U64(test, alert.stopped, 0);
    CHECK_EQ_MEM(test, alert.pub_id, sizeof alert.pub_id, none, sizeof none);
}

static void blind_answer(ctest_t *test, blind_day *day) {
    outcall_want want;
    outcall_done done;
    if (chan_watch_bench_count_kind(CHANNELS_OUTCALL_WANT) == 0) return;
    CHECK(test, chan_watch_bench_find_output(CHANNELS_OUTCALL_WANT, 0, &want, sizeof want));
    done = chan_watch_bench_make_done(want.call, 3, day->outcome, day->verdict);
    done.http_status = 401;
    CHECK(test, chan_watch_bench_answer(&done));
    day->looks += 1u;
    if (chan_watch_bench_count_kind(CHANNELS_ALERT) == 0) return;
    day->alerts += 1u;
    day->told_at = day->looks;
    blind_check_alert(test);
}

static void blind_pass(ctest_t *test, blind_day *day, uint32_t seconds) {
    const uint32_t tick_s = day->is_close != 0 ? BLIND_CLOSE_TICK_S : BLIND_TICK_S;
    day->passed_s = 0;
    while (day->passed_s < seconds) {
        CHECK(test, chan_watch_bench_tick(0));
        blind_answer(test, day);
        CHECK(test, chan_watch_bench_tick(tick_s - 1u));
        day->passed_s += tick_s;
        blind_answer(test, day);
    }
}

static void t_blind_for_a_day_is_said_once(ctest_t *test) {
    blind_day day = {.outcome = OUTCALL_OUTCOME_UNAUTHORIZED};
    blind_open(test, 1);
    blind_pass(test, &day, BLIND_DAY_S - 7200);
    CHECK_EQ_U64(test, day.alerts, 0);
    blind_pass(test, &day, 14400);
    CHECK_EQ_U64(test, day.alerts, 1);
    CHECK_EQ_U64(test, day.told_at, CHAN_WATCH_BLIND_LOOKS);
    blind_pass(test, &day, 5 * BLIND_DAY_S);
    CHECK_EQ_U64(test, day.alerts, 1);
    CHECK(test, day.looks > CHAN_WATCH_BLIND_LOOKS + UINT8_MAX);
}

static void t_blind_for_many_posts_is_said_once(ctest_t *test) {
    blind_day day = {.outcome = OUTCALL_OUTCOME_UNAUTHORIZED, .is_close = 1};
    blind_open(test, 2);
    blind_pass(test, &day, 3 * BLIND_DAY_S);
    CHECK_EQ_U64(test, day.alerts, 1);
}

static void t_blind_starts_again_after_any_answer(ctest_t *test) {
    static const uint8_t answers[2] = {CHANNELS_CHECK_PRESENT, CHANNELS_CHECK_UNSURE};
    for (uint32_t index = 0; index < 2u; index++) {
        blind_day blind = {.outcome = OUTCALL_OUTCOME_UNAUTHORIZED};
        blind_day seen = {.outcome = OUTCALL_OUTCOME_OK, .verdict = answers[index]};
        blind_open(test, 1);
        blind_pass(test, &blind, BLIND_DAY_S - 7200);
        blind_pass(test, &seen, 1800);
        CHECK(test, seen.looks > 0);
        blind_pass(test, &blind, BLIND_HALF_DAY_S);
        CHECK_EQ_U64(test, blind.alerts, 0);
        blind_pass(test, &blind, BLIND_DAY_S);
        CHECK_EQ_U64(test, blind.alerts, 1);
    }
}

static void t_blind_is_not_said_for_answers_that_are_not_sure(ctest_t *test) {
    blind_day seen = {.outcome = OUTCALL_OUTCOME_OK, .verdict = CHANNELS_CHECK_PRESENT};
    blind_day day = {.outcome = OUTCALL_OUTCOME_OK, .verdict = CHANNELS_CHECK_UNSURE};
    blind_open(test, 1);
    blind_pass(test, &seen, 1800);
    CHECK_EQ_U64(test, seen.looks, 1);
    blind_pass(test, &day, 3 * BLIND_DAY_S);
    CHECK_EQ_U64(test, day.alerts, 0);
    CHECK(test, day.looks > CHAN_WATCH_BLIND_LOOKS);
}

static void t_blind_is_remembered_over_a_restart(ctest_t *test) {
    blind_day day = {.outcome = OUTCALL_OUTCOME_UNAUTHORIZED};
    blind_open(test, 1);
    blind_pass(test, &day, 2 * BLIND_DAY_S);
    CHECK(test, chan_watch_bench_start(2));
    blind_pass(test, &day, 2 * BLIND_DAY_S);
    CHECK_EQ_U64(test, day.alerts, 1);
}

CTEST_SUITE("chan_watch_blind",
            {"for_a_day_is_said_once", t_blind_for_a_day_is_said_once},
            {"for_many_posts_is_said_once", t_blind_for_many_posts_is_said_once},
            {"starts_again_after_any_answer", t_blind_starts_again_after_any_answer},
            {"is_not_said_for_answers_that_are_not_sure", t_blind_is_not_said_for_answers_that_are_not_sure},
            {"is_remembered_over_a_restart", t_blind_is_remembered_over_a_restart})
