#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/schedule/tests/schedule_bench.h"

enum {
    ONTIME_LATE_MAX_S = 5,
    ONTIME_NEVER = 999999,
    ONTIME_HOUR_S = 3600,
    ONTIME_DAY_S = 86400,
    ONTIME_MONTH_S = 2592000,
    ONTIME_SOON_S = 120,
    ONTIME_FIVE_MINUTES_S = 300,
    ONTIME_CHANNEL = 1,
    ONTIME_PERSON = 7
};

typedef struct ontime_clock {
    uint32_t now_s;
    uint32_t due_s;
    uint32_t ticks;
    uint32_t left;
    uint32_t missed;
    int64_t late_s;
    int64_t wrong_s;
    bool time_unknown;
} ontime_clock;

static const uint32_t ontime_quiet[] = {ONTIME_HOUR_S, ONTIME_DAY_S, ONTIME_MONTH_S};
static const int64_t ontime_wrong[] = {-ONTIME_HOUR_S, -2 * ONTIME_HOUR_S};
static ontime_clock ontime;

static void ontime_take_wake(const unsigned char *payload) {
    clock_wake wake;
    uint32_t due_s;
    memcpy(&wake, payload, sizeof wake);
    due_s = (wake.from_s != 0u ? wake.from_s : ontime.now_s) + (wake.after_s > 1u ? wake.after_s : 1u);
    if (ontime.due_s == 0u || due_s < ontime.due_s) ontime.due_s = due_s;
}

static void ontime_take_due(const unsigned char *payload) {
    editorial_pub_due event;
    memcpy(&event, payload, sizeof event);
    ontime.left += 1u;
    ontime.late_s = sched_bench_now_utc() - event.due_utc;
}

static void ontime_take_outputs(void) {
    const evtest *bench = &sched_bench_kit()->bench;
    for (uint32_t index = 0; index < evtest_output_count(bench); index++) {
        const unsigned char *payload = NULL;
        ev_head head;
        if (!evtest_output(bench, index, &head, &payload)) return;
        if (head.kind == EDITORIAL_CLOCK_WAKE) ontime_take_wake(payload);
        if (head.kind == EDITORIAL_PUB_DUE) ontime_take_due(payload);
        if (head.kind == EDITORIAL_POST_MISSED) ontime.missed += 1u;
    }
}

static bool ontime_deliver(uint16_t kind, const void *payload, uint32_t len) {
    int64_t shown_s = sched_bench_now_utc() + ontime.wrong_s;
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .stored = true,
                          .time_us = ontime.time_unknown ? INT64_MIN : shown_s * 1000000};
    if (evtest_kit_deliver(sched_bench_kit(), &event) != EVTEST_OK) return false;
    ontime_take_outputs();
    return evtest_kit_fold_delivery(sched_bench_kit(), &event) == EVTEST_OK;
}

static bool ontime_tick(void) {
    clock_tick tick = {.at_s = ontime.now_s, .asked_s = ontime.now_s};
    ontime.due_s = 0u;
    ontime.ticks += 1u;
    return ontime_deliver(EDITORIAL_CLOCK_TICK, &tick, sizeof tick);
}

static bool ontime_pass(uint32_t seconds) {
    uint32_t end_s = ontime.now_s + seconds;
    while (ontime.due_s != 0u && ontime.due_s <= end_s) {
        sched_bench_advance_s(ontime.due_s - ontime.now_s);
        ontime.now_s = ontime.due_s;
        if (!ontime_tick()) return false;
    }
    sched_bench_advance_s(end_s - ontime.now_s);
    ontime.now_s = end_s;
    return true;
}

static bool ontime_open(void) {
    memset(&ontime, 0, sizeof ontime);
    ontime.late_s = ONTIME_NEVER;
    return sched_bench_open() && ontime_tick();
}

static bool ontime_restart(void) {
    ontime.now_s = 0u;
    return evtest_kit_refold(sched_bench_kit()) == EVTEST_OK && ontime_tick();
}

static bool ontime_plan(uint32_t post_num, uint32_t after_s) {
    editorial_schedule_wanted event = {.due_utc = sched_bench_now_utc() + after_s, .revision = 1u,
                                       .channel = ONTIME_CHANNEL, .actor = EDITORIAL_ORIGIN_PERSON};
    sched_bench_post_id(event.post_id, post_num);
    return ontime_deliver(EDITORIAL_SCHEDULE_CHECKED, &event, sizeof event);
}

static int64_t ontime_beyond(void) {
    return ontime.late_s >= 0 && ontime.late_s <= ONTIME_LATE_MAX_S ? 0 : ontime.late_s;
}

static void ontime_check_left(ctest_t *test, uint32_t posts) {
    CHECK_EQ_U64(test, ontime.left, posts);
    CHECK_EQ_U64(test, ontime.missed, 0u);
    CHECK_EQ_I64(test, ontime_beyond(), 0);
}

static void test_post_leaves_on_time_after_quiet(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof ontime_quiet / sizeof ontime_quiet[0]; index++) {
        CHECK(test, ontime_open());
        CHECK(test, sched_bench_approve(1u, 1u, ONTIME_PERSON));
        CHECK(test, ontime_pass(ontime_quiet[index]));
        CHECK(test, ontime_plan(1u, ONTIME_SOON_S));
        CHECK(test, ontime_pass(2u * ONTIME_HOUR_S));
        ontime_check_left(test, 1u);
    }
}

static void test_four_posts_in_a_row_leave_on_time(ctest_t *test) {
    CHECK(test, ontime_open());
    for (uint32_t post = 1u; post <= 4u; post++) {
        CHECK(test, sched_bench_approve(post, 1u, ONTIME_PERSON));
        CHECK(test, ontime_plan(post, 600u));
        CHECK(test, ontime_pass(900u));
        ontime_check_left(test, post);
    }
}

static void test_three_posts_each_after_a_quiet_hour_leave_on_time(ctest_t *test) {
    CHECK(test, ontime_open());
    for (uint32_t post = 1u; post <= 3u; post++) {
        CHECK(test, ontime_pass(ONTIME_HOUR_S));
        CHECK_EQ_U64(test, sched_bench_state()->wake_s, 0u);
        CHECK(test, sched_bench_approve(post, 1u, ONTIME_PERSON));
        CHECK(test, ontime_plan(post, ONTIME_SOON_S));
        CHECK_EQ_U64(test, sched_bench_state()->wake_s, 1u);
        CHECK(test, ontime_pass(2u * ONTIME_SOON_S));
        ontime_check_left(test, post);
    }
}

static void test_post_moved_to_an_earlier_time_leaves_on_time(ctest_t *test) {
    CHECK(test, ontime_open());
    CHECK(test, sched_bench_approve(1u, 1u, ONTIME_PERSON));
    CHECK(test, ontime_pass(ONTIME_DAY_S));
    CHECK(test, ontime_plan(1u, 3u * ONTIME_HOUR_S));
    CHECK(test, ontime_pass(1800u));
    CHECK(test, ontime_plan(1u, ONTIME_SOON_S));
    CHECK(test, ontime_pass(3u * ONTIME_HOUR_S));
    ontime_check_left(test, 1u);
}

static void test_post_leaves_on_time_after_a_restart(ctest_t *test) {
    CHECK(test, ontime_open());
    CHECK(test, sched_bench_approve(1u, 1u, ONTIME_PERSON));
    CHECK(test, sched_bench_approve(2u, 1u, ONTIME_PERSON));
    CHECK(test, ontime_pass(ONTIME_DAY_S));
    CHECK(test, ontime_plan(1u, ONTIME_SOON_S));
    CHECK(test, ontime_restart());
    CHECK(test, ontime_pass(1800u));
    ontime_check_left(test, 1u);
    CHECK(test, ontime_plan(2u, ONTIME_SOON_S));
    CHECK(test, ontime_pass(2u * ONTIME_HOUR_S));
    ontime_check_left(test, 2u);
}

static void test_a_tick_without_a_time_loses_no_wake(ctest_t *test) {
    CHECK(test, ontime_open());
    CHECK(test, sched_bench_approve(1u, 1u, ONTIME_PERSON));
    CHECK(test, sched_bench_approve(2u, 1u, ONTIME_PERSON));
    CHECK(test, ontime_plan(1u, ONTIME_SOON_S));
    CHECK(test, sched_bench_withdraw(1u, 1u, EDITORIAL_ORIGIN_PERSON, EDITORIAL_WITHDRAW_PERSON));
    ontime.time_unknown = true;
    CHECK(test, ontime_pass(ONTIME_HOUR_S));
    CHECK_EQ_U64(test, sched_bench_state()->wake_s, 0u);
    ontime.time_unknown = false;
    CHECK(test, ontime_plan(2u, ONTIME_SOON_S));
    CHECK(test, ontime_pass(2u * ONTIME_HOUR_S));
    ontime_check_left(test, 1u);
}

static void test_a_clock_set_right_lets_a_due_post_leave_soon(ctest_t *test) {
    for (uint32_t index = 0; index < sizeof ontime_wrong / sizeof ontime_wrong[0]; index++) {
        CHECK(test, ontime_open());
        CHECK(test, sched_bench_approve(1u, 1u, ONTIME_PERSON));
        ontime.wrong_s = ontime_wrong[index];
        CHECK(test, ontime_plan(1u, ONTIME_SOON_S));
        CHECK(test, ontime_pass(ONTIME_SOON_S));
        CHECK_EQ_U64(test, ontime.left, 0u);
        ontime.wrong_s = 0;
        CHECK(test, ontime_pass(ONTIME_FIVE_MINUTES_S));
        CHECK_EQ_U64(test, ontime.left, 1u);
        CHECK_EQ_U64(test, ontime.missed, 0u);
        CHECK(test, ontime.late_s >= 0 && ontime.late_s <= ONTIME_FIVE_MINUTES_S);
    }
}

static void test_a_day_with_one_post_costs_few_ticks(ctest_t *test) {
    CHECK(test, ontime_open());
    CHECK(test, sched_bench_approve(1u, 1u, ONTIME_PERSON));
    CHECK(test, ontime_plan(1u, 12u * ONTIME_HOUR_S));
    CHECK(test, ontime_pass(9u * ONTIME_HOUR_S));
    CHECK_EQ_U64(test, ontime.ticks, 10u);
    CHECK(test, ontime_pass(15u * ONTIME_HOUR_S));
    ontime_check_left(test, 1u);
    CHECK_EQ_U64(test, ontime.ticks, 47u);
    CHECK_EQ_U64(test, ontime.due_s, 0u);
}

static void test_waiting_costs_at_most_one_tick_an_hour(ctest_t *test) {
    uint32_t before = 0u;
    CHECK(test, ontime_open());
    CHECK(test, sched_bench_approve(1u, 1u, ONTIME_PERSON));
    CHECK(test, ontime_pass(ONTIME_DAY_S));
    CHECK_EQ_U64(test, ontime.ticks, 1u);
    CHECK(test, ontime_plan(1u, 10u * ONTIME_DAY_S));
    CHECK(test, ontime_pass(ONTIME_DAY_S));
    CHECK(test, ontime.ticks >= 24u && ontime.ticks <= 26u);
    CHECK(test, ontime_pass(9u * ONTIME_DAY_S + ONTIME_HOUR_S));
    ontime_check_left(test, 1u);
    before = ontime.ticks;
    CHECK(test, ontime_pass(ONTIME_MONTH_S));
    CHECK_EQ_U64(test, ontime.ticks, before);
    CHECK_EQ_U64(test, ontime.due_s, 0u);
}

CTEST_SUITE("schedule_ontime",
            {"post_leaves_on_time_after_quiet", test_post_leaves_on_time_after_quiet},
            {"four_posts_in_a_row_leave_on_time", test_four_posts_in_a_row_leave_on_time},
            {"three_posts_each_after_a_quiet_hour_leave_on_time",
             test_three_posts_each_after_a_quiet_hour_leave_on_time},
            {"post_moved_to_an_earlier_time_leaves_on_time", test_post_moved_to_an_earlier_time_leaves_on_time},
            {"post_leaves_on_time_after_a_restart", test_post_leaves_on_time_after_a_restart},
            {"a_tick_without_a_time_loses_no_wake", test_a_tick_without_a_time_loses_no_wake},
            {"a_clock_set_right_lets_a_due_post_leave_soon", test_a_clock_set_right_lets_a_due_post_leave_soon},
            {"a_day_with_one_post_costs_few_ticks", test_a_day_with_one_post_costs_few_ticks},
            {"waiting_costs_at_most_one_tick_an_hour", test_waiting_costs_at_most_one_tick_an_hour})
