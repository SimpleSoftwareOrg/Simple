#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/desk/work/site_rest/tests/site_rest_bench.h"

static void t_warning_rests_even_after_early_clear(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_decision decision;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 1u);
    CHECK_EQ_I64(test, site_rest_bench_run_started(10u, 1u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(10u, WORK_RESULT_STOPPED,
                 WORK_STOP_UNEXPECTED_SCREEN, site_rest_bench_time_us(10)), EVTEST_OK);
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(60));
    CHECK_EQ_U64(test, decision.allowed, 0u);
    CHECK_EQ_U64(test, decision.reason, 1u);
    CHECK_EQ_U64(test, decision.stop_reason, 2u);
    CHECK_EQ_U64(test, decision.run_id, 10u);
    CHECK_EQ_I64(test, decision.until_us, site_rest_bench_time_us(86410));
    CHECK_EQ_I64(test, site_rest_bench_clear(1u, 7u, WORK_STOP_UNEXPECTED_SCREEN,
                 site_rest_bench_time_us(60)), EVTEST_OK);
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(86409));
    CHECK_EQ_U64(test, decision.allowed, 0u);
    CHECK_EQ_U64(test, decision.reason, 2u);
    CHECK_EQ_I64(test, decision.until_us, site_rest_bench_time_us(86410));
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(86410));
    CHECK_EQ_U64(test, decision.allowed, 1u);
    CHECK_EQ_U64(test, decision.reason, 0u);
}

static void t_warning_clear_after_rest_allows_start(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_decision decision;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 2u);
    CHECK_EQ_I64(test, site_rest_bench_set_rest(3600u, 0u, 1800u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_started(11u, 2u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(11u, WORK_RESULT_STOPPED,
                 WORK_STOP_UNEXPECTED_SCREEN, site_rest_bench_time_us(0)), EVTEST_OK);
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(4000));
    CHECK_EQ_U64(test, decision.allowed, 0u);
    CHECK_EQ_U64(test, decision.reason, 1u);
    CHECK_EQ_I64(test, site_rest_bench_clear(2u, 9u, WORK_STOP_UNEXPECTED_SCREEN,
                 site_rest_bench_time_us(4000)), EVTEST_OK);
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(4000));
    CHECK_EQ_U64(test, decision.allowed, 1u);
    CHECK_EQ_U64(test, decision.reason, 0u);
}

static void t_warning_rest_setting_bounds_checked(ctest_t *test) {
    CHECK(test, site_rest_bench_open());
    CHECK_EQ_U64(test, site_rest_warning_rest_s(site_rest_bench_state()), 86400u);
    CHECK_EQ_U64(test, site_rest_other_rest_s(site_rest_bench_state()), 0u);
    CHECK_EQ_U64(test, site_rest_run_gap_s(site_rest_bench_state()), 1800u);
    CHECK_EQ_I64(test, site_rest_bench_set_rest(3599u, 0u, 1800u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_warning_rest_s(site_rest_bench_state()), 86400u);
    CHECK_EQ_I64(test, site_rest_bench_set_rest(2592001u, 0u, 1800u, site_rest_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_warning_rest_s(site_rest_bench_state()), 86400u);
    CHECK_EQ_I64(test, site_rest_bench_set_rest(7200u, 2592001u, 1800u, site_rest_bench_time_us(2)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_warning_rest_s(site_rest_bench_state()), 86400u);
    CHECK_EQ_I64(test, site_rest_bench_set_rest(7200u, 600u, 86401u, site_rest_bench_time_us(3)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_warning_rest_s(site_rest_bench_state()), 86400u);
    CHECK_EQ_I64(test, site_rest_bench_set_rest(2592000u, 600u, 86400u, site_rest_bench_time_us(4)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_warning_rest_s(site_rest_bench_state()), 2592000u);
    CHECK_EQ_U64(test, site_rest_other_rest_s(site_rest_bench_state()), 600u);
    CHECK_EQ_U64(test, site_rest_run_gap_s(site_rest_bench_state()), 86400u);
}

static void t_other_person_stop_default_no_rest(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_decision decision;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 3u);
    CHECK_EQ_I64(test, site_rest_bench_set_rest(3600u, 0u, 0u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_started(12u, 3u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(12u, WORK_RESULT_STOPPED,
                 WORK_STOP_LANDMARK_FAILED, site_rest_bench_time_us(0)), EVTEST_OK);
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(1));
    CHECK_EQ_U64(test, decision.allowed, 0u);
    CHECK_EQ_U64(test, decision.reason, 1u);
    CHECK_EQ_U64(test, decision.stop_reason, 1u);
    CHECK_EQ_I64(test, site_rest_bench_clear(3u, 5u, WORK_STOP_LANDMARK_FAILED,
                 site_rest_bench_time_us(1)), EVTEST_OK);
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(1));
    CHECK_EQ_U64(test, decision.allowed, 1u);
}

static void t_other_person_stop_respects_set_rest(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_decision decision;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 4u);
    CHECK_EQ_I64(test, site_rest_bench_set_rest(3600u, 600u, 0u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_started(13u, 4u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(13u, WORK_RESULT_STOPPED,
                 WORK_STOP_PREVIEW_DIFFERS, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_clear(4u, 5u, WORK_STOP_PREVIEW_DIFFERS,
                 site_rest_bench_time_us(10)), EVTEST_OK);
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(599));
    CHECK_EQ_U64(test, decision.allowed, 0u);
    CHECK_EQ_U64(test, decision.reason, 2u);
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(600));
    CHECK_EQ_U64(test, decision.allowed, 1u);
}

static void t_readback_person_stop_blocks_and_rests(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_decision decision;
    work_person_needed item;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 5u);
    CHECK_EQ_I64(test, site_rest_bench_run_started(14u, 5u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(14u, WORK_RESULT_UNKNOWN,
                 WORK_STOP_NONE, site_rest_bench_time_us(5)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_open_count(site_rest_bench_state()), 0u);
    CHECK_EQ_I64(test, site_rest_bench_readback_ended(14u, WORK_STOP_UNEXPECTED_SCREEN,
                 WORK_NEXT_PERSON, site_rest_bench_time_us(20)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_bench_count_kind(WORK_PERSON_NEEDED), 1u);
    CHECK(test, site_rest_bench_get_person_needed(0u, &item));
    CHECK_EQ_U64(test, item.run_id, 14u);
    CHECK_EQ_U64(test, item.stop_reason, 2u);
    CHECK_EQ_I64(test, item.rest_until_us, site_rest_bench_time_us(86420));
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(21));
    CHECK_EQ_U64(test, decision.allowed, 0u);
    CHECK_EQ_U64(test, decision.reason, 1u);
}

CTEST_SUITE("site_rest_warning",
            {"warning_rests_even_after_early_clear", t_warning_rests_even_after_early_clear},
            {"warning_clear_after_rest_allows_start", t_warning_clear_after_rest_allows_start},
            {"warning_rest_setting_bounds_checked", t_warning_rest_setting_bounds_checked},
            {"other_person_stop_default_no_rest", t_other_person_stop_default_no_rest},
            {"other_person_stop_respects_set_rest", t_other_person_stop_respects_set_rest},
            {"readback_person_stop_blocks_and_rests", t_readback_person_stop_blocks_and_rests})
