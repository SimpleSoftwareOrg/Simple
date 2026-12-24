#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/chan_watch/tests/chan_watch_bench.h"

enum { BLIND_CHANNEL = 3, BLIND_FIRST = 21, BLIND_DAY_S = 86400, BLIND_HALF_DAY_S = 43200, BLIND_TICK_S = 900, BLIND_CLOSE_TICK_S = 300,
       BLIND_IN_TURN_TICK_S = 450, BLIND_JUMP_S = 21600, BLIND_HOUR_S = 3600 };

typedef struct blind_day {
    uint32_t looks;
    uint32_t alerts;
    uint32_t told_at;
    uint32_t passed_s;
    uint32_t tick_s;
    uint8_t outcome;
    uint8_t verdict;
    uint8_t reserved[2];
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
    const uint32_t tick_s = day->tick_s != 0 ? day->tick_s : BLIND_TICK_S;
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
}

static void t_blind_is_not_said_again_in_six_days(ctest_t *test) {
    blind_day day = {.outcome = OUTCALL_OUTCOME_UNAUTHORIZED};
    blind_open(test, 1);
    blind_pass(test, &day, 90 * BLIND_HOUR_S);
    CHECK_EQ_U64(test, day.alerts, 1);
    CHECK(test, day.looks > CHAN_WATCH_BLIND_LOOKS + UINT8_MAX);
    day.tick_s = BLIND_JUMP_S;
    blind_pass(test, &day, 60 * BLIND_HOUR_S);
    CHECK_EQ_U64(test, day.alerts, 1);
}

static void t_blind_for_many_posts_is_said_once(ctest_t *test) {
    blind_day day = {.outcome = OUTCALL_OUTCOME_UNAUTHORIZED, .tick_s = BLIND_CLOSE_TICK_S};
    blind_open(test, 2);
    blind_pass(test, &day, BLIND_DAY_S + 2 * BLIND_HOUR_S);
    CHECK_EQ_U64(test, day.alerts, 1);
}

static void t_blind_for_many_posts_is_not_said_again_in_three_days(ctest_t *test) {
    blind_day day = {.outcome = OUTCALL_OUTCOME_UNAUTHORIZED};
    blind_open(test, 2);
    for (day.passed_s = 0; day.passed_s < 82 * BLIND_HOUR_S; day.passed_s += BLIND_IN_TURN_TICK_S) {
        CHECK(test, chan_watch_bench_tick(BLIND_IN_TURN_TICK_S - 1u));
        blind_answer(test, &day);
    }
    CHECK_EQ_U64(test, day.alerts, 1);
    CHECK(test, day.looks > 4 * CHAN_WATCH_BLIND_LOOKS + 2);
}

static void blind_starts_again_after(ctest_t *test, uint8_t answer) {
    blind_day blind = {.outcome = OUTCALL_OUTCOME_UNAUTHORIZED};
    blind_day seen = {.outcome = OUTCALL_OUTCOME_OK, .verdict = answer};
    blind_open(test, 1);
    blind_pass(test, &blind, BLIND_DAY_S - 7200);
    blind_pass(test, &seen, 1800);
    CHECK(test, seen.looks > 0);
    blind_pass(test, &blind, BLIND_HALF_DAY_S);
    CHECK_EQ_U64(test, blind.alerts, 0);
    blind_pass(test, &blind, BLIND_DAY_S);
    CHECK_EQ_U64(test, blind.alerts, 1);
}

static void t_blind_starts_again_after_a_post_that_is_there(ctest_t *test) {
    blind_starts_again_after(test, CHANNELS_CHECK_PRESENT);
}

static void t_blind_starts_again_after_an_answer_that_is_not_sure(ctest_t *test) {
    blind_starts_again_after(test, CHANNELS_CHECK_UNSURE);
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
            {"is_not_said_again_in_six_days", t_blind_is_not_said_again_in_six_days},
            {"for_many_posts_is_said_once", t_blind_for_many_posts_is_said_once},
            {"for_many_posts_is_not_said_again_in_three_days", t_blind_for_many_posts_is_not_said_again_in_three_days},
            {"starts_again_after_a_post_that_is_there", t_blind_starts_again_after_a_post_that_is_there},
            {"starts_again_after_an_answer_that_is_not_sure", t_blind_starts_again_after_an_answer_that_is_not_sure},
            {"is_not_said_for_answers_that_are_not_sure", t_blind_is_not_said_for_answers_that_are_not_sure},
            {"is_remembered_over_a_restart", t_blind_is_remembered_over_a_restart})
