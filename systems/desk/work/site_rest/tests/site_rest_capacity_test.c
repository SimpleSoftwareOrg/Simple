#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/site_rest/tests/site_rest_bench.h"

static void t_limits_pinned_by_literal(ctest_t *test) {
    CHECK_EQ_U64(test, SITE_REST_MAX_SITES, 32u);
    CHECK_EQ_U64(test, SITE_REST_MAX_ITEMS, 256u);
    CHECK_EQ_U64(test, SITE_REST_MAX_RUNS, 64u);
    CHECK_EQ_U64(test, SITE_REST_IDLE, 0u);
    CHECK_EQ_U64(test, SITE_REST_ACTIVE, 1u);
    CHECK_EQ_U64(test, SITE_REST_WAITING_PERSON, 2u);
    CHECK_EQ_U64(test, SITE_REST_RESTING, 3u);
    CHECK_EQ_U64(test, WORK_WARN_REST_DEFAULT_S, 86400u);
    CHECK_EQ_U64(test, WORK_WARN_REST_MIN_S, 3600u);
    CHECK_EQ_U64(test, WORK_WARN_REST_MAX_S, 2592000u);
    CHECK_EQ_U64(test, WORK_OTHER_REST_DEFAULT_S, 0u);
    CHECK_EQ_U64(test, WORK_RUN_GAP_DEFAULT_S, 1800u);
    CHECK_EQ_U64(test, WORK_RUN_GAP_MAX_S, 86400u);
    CHECK_EQ_U64(test, WORK_START_ALLOWED, 0u);
    CHECK_EQ_U64(test, WORK_START_WAITS_PERSON, 1u);
    CHECK_EQ_U64(test, WORK_START_RESTING, 2u);
    CHECK_EQ_U64(test, WORK_START_OUTSIDE_HOURS, 3u);
    CHECK_EQ_U64(test, WORK_START_TOO_SOON, 4u);
    CHECK_EQ_U64(test, WORK_START_OTHER_ACTIVE, 5u);
    CHECK_EQ_U64(test, WORK_CLEAR_REFUSE_UNKNOWN_SITE, 1u);
    CHECK_EQ_U64(test, WORK_CLEAR_REFUSE_NOTHING_OPEN, 2u);
    CHECK_EQ_U64(test, WORK_CLEAR_REFUSE_BAD_PERSON, 3u);
    CHECK_EQ_U64(test, WORK_CLEAR_REFUSE_BAD_REASON, 4u);
}

static void t_restart_refold_same_decision(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_decision before;
    site_rest_decision after;
    site_rest_site_info info;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 9u);
    CHECK_EQ_I64(test, site_rest_bench_set_rest(7200u, 300u, 900u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_set_hours(480u, 1200u, 1u, site_rest_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_started(5u, 9u, site_rest_bench_time_us(10)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(5u, WORK_RESULT_STOPPED,
                 WORK_STOP_UNEXPECTED_SCREEN, site_rest_bench_time_us(20)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_tick(site_rest_bench_time_us(100)), EVTEST_OK);
    before = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(100));
    CHECK(test, site_rest_get_site(site_rest_bench_state(), site_key, site_rest_bench_time_us(100), &info));
    CHECK_EQ_U64(test, info.state_code, 2u);
    CHECK_EQ_U64(test, info.wait_stop_reason, 2u);
    CHECK_EQ_U64(test, info.wait_run_id, 5u);
    CHECK_EQ_I64(test, info.rest_until_us, site_rest_bench_time_us(7220));
    CHECK_EQ_I64(test, info.gap_until_us, site_rest_bench_time_us(920));
    CHECK_EQ_I64(test, evtest_kit_refold(site_rest_bench_kit()), EVTEST_OK);
    after = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(100));
    CHECK_EQ_MEM(test, &before, sizeof before, &after, sizeof after);
}

static void t_eviction_skips_waiting_and_resting_sites(ctest_t *test) {
    uint8_t key_wait[WORK_HASH_BYTES];
    uint8_t key_rest[WORK_HASH_BYTES];
    uint8_t key_idle[WORK_HASH_BYTES];
    site_rest_site_info info;
    CHECK(test, site_rest_bench_open());
    CHECK_EQ_I64(test, site_rest_bench_set_rest(3600u, 0u, 0u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_started(1u, 0u, site_rest_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(1u, WORK_RESULT_STOPPED,
                 WORK_STOP_LANDMARK_FAILED, site_rest_bench_time_us(2)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_started(2u, 1u, site_rest_bench_time_us(3)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(2u, WORK_RESULT_STOPPED,
                 WORK_STOP_UNEXPECTED_SCREEN, site_rest_bench_time_us(4)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_clear(1u, 1u, WORK_STOP_UNEXPECTED_SCREEN,
                 site_rest_bench_time_us(5)), EVTEST_OK);
    for (uint8_t seed = 2u; seed < 32u; seed++) {
        CHECK_EQ_I64(test, site_rest_bench_run_started(10u + seed, seed, site_rest_bench_time_us(6)), EVTEST_OK);
        CHECK_EQ_I64(test, site_rest_bench_run_ended_at(10u + seed, WORK_RESULT_DONE,
                     WORK_STOP_NONE, site_rest_bench_time_us(7)), EVTEST_OK);
    }
    CHECK_EQ_U64(test, site_rest_site_count(site_rest_bench_state()), 32u);
    CHECK_EQ_I64(test, site_rest_bench_run_started(99u, 99u, site_rest_bench_time_us(10)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_site_count(site_rest_bench_state()), 32u);
    site_rest_bench_key(key_wait, 0u);
    site_rest_bench_key(key_rest, 1u);
    site_rest_bench_key(key_idle, 2u);
    CHECK(test, site_rest_get_site(site_rest_bench_state(), key_wait, site_rest_bench_time_us(10), &info));
    CHECK(test, site_rest_get_site(site_rest_bench_state(), key_rest, site_rest_bench_time_us(10), &info));
    CHECK(test, !site_rest_get_site(site_rest_bench_state(), key_idle, site_rest_bench_time_us(10), &info));
}

static void t_all_blocked_drops_new_site_without_evicting(ctest_t *test) {
    uint8_t key_extra[WORK_HASH_BYTES];
    site_rest_site_info info;
    CHECK(test, site_rest_bench_open());
    for (uint8_t seed = 0u; seed < 32u; seed++) {
        uint32_t run_id = (uint32_t)seed + 1u;
        CHECK_EQ_I64(test, site_rest_bench_run_started(run_id, seed, site_rest_bench_time_us(seed)), EVTEST_OK);
        CHECK_EQ_I64(test, site_rest_bench_run_ended_at(run_id, WORK_RESULT_STOPPED,
                     WORK_STOP_LANDMARK_FAILED, site_rest_bench_time_us(seed + 1)), EVTEST_OK);
    }
    CHECK_EQ_U64(test, site_rest_site_count(site_rest_bench_state()), 32u);
    CHECK_EQ_U64(test, site_rest_open_count(site_rest_bench_state()), 32u);
    CHECK_EQ_I64(test, site_rest_bench_run_started(100u, 88u, site_rest_bench_time_us(100)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_site_count(site_rest_bench_state()), 32u);
    site_rest_bench_key(key_extra, 88u);
    CHECK(test, !site_rest_get_site(site_rest_bench_state(), key_extra, site_rest_bench_time_us(100), &info));
}

CTEST_SUITE("site_rest_capacity",
            {"limits_pinned_by_literal", t_limits_pinned_by_literal},
            {"restart_refold_same_decision", t_restart_refold_same_decision},
            {"eviction_skips_waiting_and_resting_sites", t_eviction_skips_waiting_and_resting_sites},
            {"all_blocked_drops_new_site_without_evicting", t_all_blocked_drops_new_site_without_evicting})
