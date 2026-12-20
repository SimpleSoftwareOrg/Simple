#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/tests/schedule_bench.h"

static schedule_state restarted_state;
static schedule_state refold_copy;
static schedule_tick_result restart_result;

static void test_restart_does_not_fire_already_due_publication_twice(ctest_t *test) {
    clock_tick tick;
    ev_head head;
    int64_t due_utc = SCHED_BENCH_START_UTC + 10;
    CHECK(test, sched_bench_open());
    CHECK(test, sched_bench_approve(1u, 1u, 7u));
    CHECK(test, sched_bench_schedule(1u, 1u, 1u, due_utc));
    sched_bench_advance_s(10u);
    head = sched_bench_tick_head(10u, &tick);
    CHECK(test, schedule_on_tick(sched_bench_state(), &head, &tick, &restart_result));
    CHECK_EQ_U64(test, restart_result.due_count, 1u);
    CHECK(test, sched_bench_fold_pub_due(&restart_result.due[0]));
    schedule_init(&restarted_state);
    CHECK(test, sched_bench_log_replay(&restarted_state));
    CHECK_EQ_U64(test, schedule_fired_count(&restarted_state), 1u);
    CHECK_EQ_U64(test, schedule_scheduled_count(&restarted_state), 0u);
    CHECK(test, schedule_has_fired(&restarted_state, restart_result.due[0].pub_id));
    sched_bench_advance_s(5u);
    head = sched_bench_tick_head(15u, &tick);
    CHECK(test, schedule_on_tick(&restarted_state, &head, &tick, &restart_result));
    CHECK_EQ_U64(test, restart_result.due_count, 0u);
    CHECK_EQ_U64(test, restart_result.missed_count, 0u);
    CHECK_EQ_U64(test, restart_result.wake.active, 0u);
}

static void test_restart_fires_due_within_default_limit_at_once(ctest_t *test) {
    clock_tick tick;
    ev_head head;
    int64_t due_utc = SCHED_BENCH_START_UTC + 100;
    CHECK(test, sched_bench_open());
    CHECK(test, sched_bench_approve(2u, 1u, 7u));
    CHECK(test, sched_bench_schedule(2u, 1u, 1u, due_utc));
    schedule_init(&restarted_state);
    CHECK(test, sched_bench_log_replay(&restarted_state));
    sched_bench_advance_s(100u + 21600u);
    head = sched_bench_tick_head(21700u, &tick);
    CHECK(test, schedule_on_tick(&restarted_state, &head, &tick, &restart_result));
    CHECK_EQ_U64(test, restart_result.due_count, 1u);
    CHECK_EQ_U64(test, restart_result.missed_count, 0u);
    CHECK_EQ_I64(test, restart_result.due[0].due_utc, due_utc);
}

static void test_restart_reports_missed_past_default_limit_and_sends_nothing(ctest_t *test) {
    clock_tick tick;
    ev_head head;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    int64_t due_utc = SCHED_BENCH_START_UTC + 100;
    CHECK(test, sched_bench_open());
    CHECK(test, sched_bench_approve(3u, 1u, 7u));
    CHECK(test, sched_bench_schedule(3u, 1u, 4u, due_utc));
    schedule_init(&restarted_state);
    CHECK(test, sched_bench_log_replay(&restarted_state));
    sched_bench_advance_s(100u + 21601u);
    head = sched_bench_tick_head(21701u, &tick);
    CHECK(test, schedule_on_tick(&restarted_state, &head, &tick, &restart_result));
    CHECK_EQ_U64(test, restart_result.due_count, 0u);
    CHECK_EQ_U64(test, restart_result.missed_count, 1u);
    sched_bench_post_id(post_id, 3u);
    CHECK_EQ_MEM(test, restart_result.missed[0].post_id, 16u, post_id, 16u);
    CHECK_EQ_I64(test, restart_result.missed[0].due_utc, due_utc);
    CHECK_EQ_U64(test, restart_result.missed[0].revision, 1u);
    CHECK_EQ_U64(test, restart_result.missed[0].channel, 4u);
    CHECK(test, schedule_mark_missed(&restarted_state, &restart_result.missed[0]));
    CHECK_EQ_U64(test, schedule_missed_count(&restarted_state), 1u);
    CHECK(test, schedule_on_tick(&restarted_state, &head, &tick, &restart_result));
    CHECK_EQ_U64(test, restart_result.due_count, 0u);
    CHECK_EQ_U64(test, restart_result.missed_count, 0u);
}

static void test_missed_limit_setting_bounds_and_effect(ctest_t *test) {
    clock_tick tick;
    ev_head head;
    int64_t due_utc = SCHED_BENCH_START_UTC;
    CHECK(test, sched_bench_open());
    memset(&restarted_state, 0, sizeof restarted_state);
    CHECK_EQ_U64(test, schedule_missed_limit(&restarted_state), 21600u);
    CHECK(test, !schedule_set_missed_limit(sched_bench_state(), 59u));
    CHECK(test, !schedule_set_missed_limit(sched_bench_state(), 604801u));
    CHECK(test, schedule_set_missed_limit(sched_bench_state(), 60u));
    CHECK_EQ_U64(test, schedule_missed_limit(sched_bench_state()), 60u);
    CHECK(test, sched_bench_approve(1u, 1u, 1u));
    CHECK(test, sched_bench_schedule(1u, 1u, 1u, due_utc));
    sched_bench_advance_s(61u);
    head = sched_bench_tick_head(61u, &tick);
    CHECK(test, schedule_on_tick(sched_bench_state(), &head, &tick, &restart_result));
    CHECK_EQ_U64(test, restart_result.due_count, 0u);
    CHECK_EQ_U64(test, restart_result.missed_count, 1u);
    CHECK(test, schedule_set_missed_limit(sched_bench_state(), 604800u));
    CHECK(test, schedule_on_tick(sched_bench_state(), &head, &tick, &restart_result));
    CHECK_EQ_U64(test, restart_result.due_count, 1u);
    CHECK_EQ_U64(test, restart_result.missed_count, 0u);
}

static void test_out_of_order_pub_due_then_scheduled_never_fires_twice(ctest_t *test) {
    editorial_pub_due due;
    clock_tick tick;
    ev_head head;
    CHECK(test, sched_bench_open());
    memset(&due, 0, sizeof due);
    sched_bench_post_id(due.post_id, 5u);
    due.due_utc = SCHED_BENCH_START_UTC + 10;
    due.revision = 1u;
    due.channel = 2u;
    due.mode = 1u;
    CHECK(test, publications_key(due.post_id, 1u, 2u, due.pub_id));
    CHECK(test, sched_bench_fold_pub_due(&due));
    CHECK(test, sched_bench_approve(5u, 1u, 3u));
    CHECK(test, sched_bench_schedule(5u, 1u, 2u, due.due_utc));
    CHECK_EQ_U64(test, schedule_scheduled_count(sched_bench_state()), 0u);
    sched_bench_advance_s(20u);
    head = sched_bench_tick_head(20u, &tick);
    CHECK(test, schedule_on_tick(sched_bench_state(), &head, &tick, &restart_result));
    CHECK_EQ_U64(test, restart_result.due_count, 0u);
}

static void test_extreme_int64_timestamps_do_not_overflow(ctest_t *test) {
    clock_tick tick = {.at_s = 1u};
    ev_head head = {.time_us = INT64_MAX};
    CHECK(test, sched_bench_open());
    CHECK(test, sched_bench_approve(8u, 1u, 1u));
    CHECK(test, sched_bench_schedule(8u, 1u, 1u, INT64_MIN));
    CHECK(test, schedule_on_tick(sched_bench_state(), &head, &tick, &restart_result));
    CHECK_EQ_U64(test, restart_result.due_count, 0u);
    CHECK_EQ_U64(test, restart_result.missed_count, 1u);
}

static void test_evtest_kit_refold_matches_state(ctest_t *test) {
    CHECK(test, sched_bench_open());
    CHECK(test, sched_bench_approve(1u, 1u, 7u));
    CHECK(test, sched_bench_schedule(1u, 1u, 1u, SCHED_BENCH_START_UTC + 100));
    CHECK(test, sched_bench_approve(2u, 1u, 7u));
    CHECK(test, sched_bench_schedule(2u, 1u, 2u, SCHED_BENCH_START_UTC + 200));
    CHECK(test, sched_bench_stale(1u, 1u, EDITORIAL_STALE_EVENT_CANCELLED));
    memcpy(&refold_copy, sched_bench_state(), sizeof refold_copy);
    CHECK_EQ_I64(test, evtest_kit_refold(sched_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, &refold_copy, sizeof refold_copy, sched_bench_state(), sizeof refold_copy);
}

CTEST_SUITE("schedule_restart",
    {"restart_does_not_fire_already_due_publication_twice", test_restart_does_not_fire_already_due_publication_twice},
    {"restart_fires_due_within_default_limit_at_once", test_restart_fires_due_within_default_limit_at_once},
    {"restart_reports_missed_past_default_limit_and_sends_nothing",
     test_restart_reports_missed_past_default_limit_and_sends_nothing},
    {"missed_limit_setting_bounds_and_effect", test_missed_limit_setting_bounds_and_effect},
    {"out_of_order_pub_due_then_scheduled_never_fires_twice",
     test_out_of_order_pub_due_then_scheduled_never_fires_twice},
    {"extreme_int64_timestamps_do_not_overflow", test_extreme_int64_timestamps_do_not_overflow},
    {"evtest_kit_refold_matches_state", test_evtest_kit_refold_matches_state})
