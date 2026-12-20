#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/desk/work/site_rest/tests/site_rest_bench.h"

static void t_working_hours_edges_and_default(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_decision decision;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 1u);
    CHECK(test, !site_rest_hours_enabled(site_rest_bench_state()));
    CHECK_EQ_U64(test, site_rest_may_start(site_rest_bench_state(), site_key,
                 site_rest_bench_time_us(0)).allowed, 1u);
    CHECK_EQ_I64(test, site_rest_bench_set_hours(540u, 1020u, 1u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK(test, site_rest_hours_enabled(site_rest_bench_state()));
    CHECK_EQ_U64(test, site_rest_work_start_min(site_rest_bench_state()), 540u);
    CHECK_EQ_U64(test, site_rest_work_end_min(site_rest_bench_state()), 1020u);
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(539 * 60 + 59));
    CHECK_EQ_U64(test, decision.allowed, 0u);
    CHECK_EQ_U64(test, decision.reason, 3u);
    CHECK_EQ_U64(test, site_rest_may_start(site_rest_bench_state(), site_key,
                 site_rest_bench_time_us(540 * 60)).allowed, 1u);
    CHECK_EQ_U64(test, site_rest_may_start(site_rest_bench_state(), site_key,
                 site_rest_bench_time_us(1019 * 60 + 59)).allowed, 1u);
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(1020 * 60));
    CHECK_EQ_U64(test, decision.allowed, 0u);
    CHECK_EQ_U64(test, decision.reason, 3u);
}

static void t_working_hours_across_midnight(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_decision decision;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 2u);
    CHECK_EQ_I64(test, site_rest_bench_set_hours(1320u, 360u, 1u, site_rest_bench_time_us(0)), EVTEST_OK);
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(1319 * 60 + 59));
    CHECK_EQ_U64(test, decision.allowed, 0u);
    CHECK_EQ_U64(test, decision.reason, 3u);
    CHECK_EQ_U64(test, site_rest_may_start(site_rest_bench_state(), site_key,
                 site_rest_bench_time_us(1320 * 60)).allowed, 1u);
    CHECK_EQ_U64(test, site_rest_may_start(site_rest_bench_state(), site_key,
                 site_rest_bench_time_us(1439 * 60 + 59)).allowed, 1u);
    CHECK_EQ_U64(test, site_rest_may_start(site_rest_bench_state(), site_key,
                 site_rest_bench_time_us(0)).allowed, 1u);
    CHECK_EQ_U64(test, site_rest_may_start(site_rest_bench_state(), site_key,
                 site_rest_bench_time_us(359 * 60 + 59)).allowed, 1u);
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(360 * 60));
    CHECK_EQ_U64(test, decision.allowed, 0u);
    CHECK_EQ_U64(test, decision.reason, 3u);
}

static void t_working_hours_invalid_ignored_and_equal_open(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 3u);
    CHECK_EQ_I64(test, site_rest_bench_set_hours(1440u, 10u, 1u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK(test, !site_rest_hours_enabled(site_rest_bench_state()));
    CHECK_EQ_I64(test, site_rest_bench_set_hours(10u, 1440u, 1u, site_rest_bench_time_us(1)), EVTEST_OK);
    CHECK(test, !site_rest_hours_enabled(site_rest_bench_state()));
    CHECK_EQ_I64(test, site_rest_bench_set_hours(10u, 20u, 2u, site_rest_bench_time_us(2)), EVTEST_OK);
    CHECK(test, !site_rest_hours_enabled(site_rest_bench_state()));
    CHECK_EQ_I64(test, site_rest_bench_set_hours(600u, 600u, 1u, site_rest_bench_time_us(3)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_may_start(site_rest_bench_state(), site_key,
                 site_rest_bench_time_us(0)).allowed, 1u);
    CHECK_EQ_U64(test, site_rest_may_start(site_rest_bench_state(), site_key,
                 site_rest_bench_time_us(600 * 60)).allowed, 1u);
}

static void t_gap_between_runs_enforced(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_decision decision;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 4u);
    CHECK_EQ_I64(test, site_rest_bench_run_started(1u, 4u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(1u, WORK_RESULT_DONE,
                 WORK_STOP_NONE, site_rest_bench_time_us(100)), EVTEST_OK);
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(1899));
    CHECK_EQ_U64(test, decision.allowed, 0u);
    CHECK_EQ_U64(test, decision.reason, 4u);
    CHECK_EQ_I64(test, decision.until_us, site_rest_bench_time_us(1900));
    CHECK_EQ_U64(test, site_rest_may_start(site_rest_bench_state(), site_key,
                 site_rest_bench_time_us(1900)).allowed, 1u);
    CHECK_EQ_I64(test, site_rest_bench_set_rest(3600u, 0u, 0u, site_rest_bench_time_us(1901)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_run_gap_s(site_rest_bench_state()), 0u);
    CHECK_EQ_U64(test, site_rest_may_start(site_rest_bench_state(), site_key,
                 site_rest_bench_time_us(101)).allowed, 1u);
}

static void t_one_site_active_at_a_time(ctest_t *test) {
    uint8_t site_one[WORK_HASH_BYTES];
    uint8_t site_two[WORK_HASH_BYTES];
    site_rest_decision decision;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_one, 10u);
    site_rest_bench_key(site_two, 11u);
    CHECK_EQ_I64(test, site_rest_bench_run_started(42u, 10u, site_rest_bench_time_us(0)), EVTEST_OK);
    decision = site_rest_may_start(site_rest_bench_state(), site_two, site_rest_bench_time_us(10));
    CHECK_EQ_U64(test, decision.allowed, 0u);
    CHECK_EQ_U64(test, decision.reason, 5u);
    CHECK_EQ_U64(test, decision.run_id, 42u);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(42u, WORK_RESULT_DONE,
                 WORK_STOP_NONE, site_rest_bench_time_us(20)), EVTEST_OK);
    decision = site_rest_may_start(site_rest_bench_state(), site_two, site_rest_bench_time_us(21));
    CHECK_EQ_U64(test, decision.allowed, 1u);
}

CTEST_SUITE("site_rest_schedule",
            {"working_hours_edges_and_default", t_working_hours_edges_and_default},
            {"working_hours_across_midnight", t_working_hours_across_midnight},
            {"working_hours_invalid_ignored_and_equal_open", t_working_hours_invalid_ignored_and_equal_open},
            {"gap_between_runs_enforced", t_gap_between_runs_enforced},
            {"one_site_active_at_a_time", t_one_site_active_at_a_time})
