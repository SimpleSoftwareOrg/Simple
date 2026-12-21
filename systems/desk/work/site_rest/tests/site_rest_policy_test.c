#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/site_rest/tests/site_rest_bench.h"

static site_rest_state site_rest_policy_saved;

static bool site_rest_policy_warn(uint32_t run_id, uint8_t site_seed, int64_t time_us) {
    if (site_rest_bench_run_started(run_id, site_seed, time_us) != EVTEST_OK) return false;
    return site_rest_bench_run_ended_at(run_id, WORK_RESULT_STOPPED,
                                        WORK_STOP_UNEXPECTED_SCREEN, time_us) == EVTEST_OK;
}

static bool site_rest_policy_fold_event(uint16_t kind, const void *payload, uint32_t len,
                                        int64_t time_us) {
    evtest_event event = {.kind = kind, .len = len, .payload = payload, .time_us = time_us,
                          .stored = true};
    return evtest_kit_fold(site_rest_bench_kit(), &event) == EVTEST_OK;
}

static void t_policy_limits_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, SITE_REST_WARN_CAP_S, 2592000u);
    CHECK_EQ_U64(test, SITE_REST_WARN_WINDOW_S, 604800u);
    CHECK_EQ_U64(test, SITE_REST_WARNING_SLOTS, 16u);
    CHECK_EQ_U64(test, WORK_START_DISABLED, 6u);
    CHECK_EQ_U64(test, WORK_START_REFUSE_MAX, 6u);
}

static void t_first_warning_rests_base_day(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_site_info info;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 1u);
    CHECK(test, site_rest_policy_warn(1u, 1u, site_rest_bench_time_us(0)));
    CHECK(test, site_rest_get_site(site_rest_bench_state(), site_key,
                                   site_rest_bench_time_us(10), &info));
    CHECK_EQ_U64(test, info.rest_length_s, 86400u);
    CHECK_EQ_I64(test, info.rest_until_us, site_rest_bench_time_us(86400));
    CHECK_EQ_U64(test, info.warnings_7d, 1u);
    CHECK_EQ_U64(test, info.enabled, 1u);
}

static void t_repeat_inside_seven_days_doubles(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_site_info info;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 2u);
    CHECK(test, site_rest_policy_warn(1u, 2u, site_rest_bench_time_us(0)));
    CHECK(test, site_rest_policy_warn(2u, 2u, site_rest_bench_time_us(604799)));
    CHECK(test, site_rest_get_site(site_rest_bench_state(), site_key,
                                   site_rest_bench_time_us(604799), &info));
    CHECK_EQ_U64(test, info.rest_length_s, 172800u);
    CHECK_EQ_I64(test, info.rest_until_us, site_rest_bench_time_us(777599));
    CHECK_EQ_U64(test, info.warnings_7d, 2u);
}

static void t_repeat_after_seven_days_resets_base(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_site_info info;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 3u);
    CHECK(test, site_rest_policy_warn(1u, 3u, site_rest_bench_time_us(0)));
    CHECK(test, site_rest_policy_warn(2u, 3u, site_rest_bench_time_us(604801)));
    CHECK(test, site_rest_get_site(site_rest_bench_state(), site_key,
                                   site_rest_bench_time_us(604801), &info));
    CHECK_EQ_U64(test, info.rest_length_s, 86400u);
    CHECK_EQ_I64(test, info.rest_until_us, site_rest_bench_time_us(691201));
    CHECK_EQ_U64(test, info.warnings_7d, 1u);
}

static void t_warning_rest_doubling_caps_at_thirty_days(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_site_info info;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 4u);
    for (uint32_t index = 0u; index < 7u; index++) {
        CHECK(test, site_rest_policy_warn(index + 1u, 4u, site_rest_bench_time_us((int64_t)index)));
    }
    CHECK(test, site_rest_get_site(site_rest_bench_state(), site_key,
                                   site_rest_bench_time_us(7), &info));
    CHECK_EQ_U64(test, info.rest_length_s, 2592000u);
    CHECK_EQ_I64(test, info.rest_until_us, site_rest_bench_time_us(6 + 2592000));
    CHECK_EQ_U64(test, info.warnings_7d, 7u);
}

static void t_two_sites_rest_and_switch_independent(ctest_t *test) {
    uint8_t key_one[WORK_HASH_BYTES];
    uint8_t key_two[WORK_HASH_BYTES];
    site_rest_decision decision;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(key_one, 10u);
    site_rest_bench_key(key_two, 11u);
    CHECK(test, site_rest_policy_warn(1u, 10u, site_rest_bench_time_us(0)));
    decision = site_rest_may_start(site_rest_bench_state(), key_two, site_rest_bench_time_us(20));
    CHECK_EQ_U64(test, decision.allowed, 1u);
    CHECK_EQ_I64(test, site_rest_bench_set_enabled(10u, 0u, site_rest_bench_time_us(21)), EVTEST_OK);
    decision = site_rest_may_start(site_rest_bench_state(), key_one, site_rest_bench_time_us(22));
    CHECK_EQ_U64(test, decision.reason, 6u);
    decision = site_rest_may_start(site_rest_bench_state(), key_two, site_rest_bench_time_us(22));
    CHECK_EQ_U64(test, decision.allowed, 1u);
    CHECK_EQ_I64(test, site_rest_bench_rest_site(10u, 60u, site_rest_bench_time_us(23)), EVTEST_OK);
    decision = site_rest_may_start(site_rest_bench_state(), key_two, site_rest_bench_time_us(24));
    CHECK_EQ_U64(test, decision.allowed, 1u);
}

static void t_disabled_site_never_claimed(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    work_site_start_refused refused;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 5u);
    CHECK_EQ_I64(test, site_rest_bench_set_enabled(5u, 0u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK(test, !site_rest_site_enabled(site_rest_bench_state(), site_key));
    CHECK_EQ_I64(test, site_rest_bench_run_wanted(5u, site_rest_bench_time_us(1)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_bench_count_kind(WORK_SITE_START_ALLOWED), 0u);
    CHECK_EQ_U64(test, site_rest_bench_count_kind(WORK_SITE_START_REFUSED), 1u);
    CHECK(test, site_rest_bench_get_start_refused(0u, &refused));
    CHECK_EQ_U64(test, refused.reason, 6u);
    CHECK_EQ_I64(test, site_rest_bench_set_enabled(5u, 1u, site_rest_bench_time_us(2)), EVTEST_OK);
    CHECK(test, site_rest_site_enabled(site_rest_bench_state(), site_key));
    CHECK_EQ_I64(test, site_rest_bench_run_wanted(5u, site_rest_bench_time_us(3)), EVTEST_OK);
    CHECK_EQ_U64(test, site_rest_bench_count_kind(WORK_SITE_START_ALLOWED), 1u);
}

static void t_disable_does_not_interrupt_active_run(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_site_info info;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 6u);
    CHECK_EQ_I64(test, site_rest_bench_run_started(7u, 6u, site_rest_bench_time_us(0)), EVTEST_OK);
    CHECK_EQ_I64(test, site_rest_bench_set_enabled(6u, 0u, site_rest_bench_time_us(1)), EVTEST_OK);
    CHECK(test, site_rest_get_site(site_rest_bench_state(), site_key,
                                   site_rest_bench_time_us(2), &info));
    CHECK_EQ_U64(test, info.active, 1u);
    CHECK_EQ_U64(test, info.state_code, 1u);
    CHECK_EQ_I64(test, site_rest_bench_run_ended_at(7u, WORK_RESULT_DONE,
                 WORK_STOP_NONE, site_rest_bench_time_us(3)), EVTEST_OK);
    CHECK(test, site_rest_get_site(site_rest_bench_state(), site_key,
                                   site_rest_bench_time_us(4), &info));
    CHECK_EQ_U64(test, info.active, 0u);
}

static void t_person_rest_ends_by_time(ctest_t *test) {
    uint8_t site_key[WORK_HASH_BYTES];
    site_rest_site_info info;
    site_rest_decision decision;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(site_key, 3u);
    CHECK_EQ_I64(test, site_rest_bench_rest_site(3u, 30u, site_rest_bench_time_us(100)), EVTEST_OK);
    CHECK(test, site_rest_get_site(site_rest_bench_state(), site_key,
                                   site_rest_bench_time_us(1899), &info));
    CHECK_EQ_U64(test, info.resting, 1u);
    CHECK_EQ_U64(test, info.rest_length_s, 1800u);
    CHECK_EQ_U64(test, info.enabled, 1u);
    CHECK_EQ_U64(test, info.warnings_7d, 0u);
    CHECK_EQ_I64(test, info.rest_until_us, site_rest_bench_time_us(1900));
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(1899));
    CHECK_EQ_U64(test, decision.reason, 2u);
    decision = site_rest_may_start(site_rest_bench_state(), site_key, site_rest_bench_time_us(1900));
    CHECK_EQ_U64(test, decision.allowed, 1u);
}

static void t_old_log_folds_same_state(ctest_t *test) {
    work_run_started started = {.run_id = 9u, .step_count = 1u, .site_id = 7u};
    work_run_ended ended = {.run_id = 9u, .result = WORK_RESULT_STOPPED,
                            .stop_reason = WORK_STOP_UNEXPECTED_SCREEN, .next_action = WORK_NEXT_PERSON};
    work_person_needed needed = {.rest_until_us = site_rest_bench_time_us(86410), .run_id = 9u,
                                 .stop_reason = WORK_STOP_UNEXPECTED_SCREEN};
    work_tick tick = {.count = 1u};
    site_rest_site_info info;
    CHECK(test, site_rest_bench_open());
    site_rest_bench_key(needed.site_key, 7u);
    CHECK(test, site_rest_policy_fold_event(WORK_RUN_STARTED, &started, sizeof started,
                                            site_rest_bench_time_us(0)));
    CHECK(test, site_rest_policy_fold_event(WORK_RUN_ENDED, &ended, sizeof ended,
                                            site_rest_bench_time_us(10)));
    CHECK(test, site_rest_policy_fold_event(WORK_PERSON_NEEDED, &needed, sizeof needed,
                                            site_rest_bench_time_us(10)));
    CHECK(test, site_rest_policy_fold_event(WORK_TICK, &tick, sizeof tick, site_rest_bench_time_us(20)));
    CHECK(test, site_rest_get_site(site_rest_bench_state(), needed.site_key,
                                   site_rest_bench_time_us(20), &info));
    CHECK_EQ_U64(test, info.enabled, 1u);
    CHECK_EQ_U64(test, info.rest_length_s, 86400u);
    CHECK_EQ_I64(test, info.rest_until_us, site_rest_bench_time_us(86410));
    CHECK_EQ_U64(test, info.warnings_7d, 1u);
    memcpy(&site_rest_policy_saved, site_rest_bench_state(), sizeof site_rest_policy_saved);
    CHECK_EQ_I64(test, evtest_kit_refold(site_rest_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, &site_rest_policy_saved, sizeof site_rest_policy_saved,
                 site_rest_bench_state(), sizeof site_rest_policy_saved);
}

CTEST_SUITE("site_rest_policy",
            {"policy_limits_pinned", t_policy_limits_pinned},
            {"first_warning_rests_base_day", t_first_warning_rests_base_day},
            {"repeat_inside_seven_days_doubles", t_repeat_inside_seven_days_doubles},
            {"repeat_after_seven_days_resets_base", t_repeat_after_seven_days_resets_base},
            {"warning_rest_doubling_caps_at_thirty_days", t_warning_rest_doubling_caps_at_thirty_days},
            {"two_sites_rest_and_switch_independent", t_two_sites_rest_and_switch_independent},
            {"disabled_site_never_claimed", t_disabled_site_never_claimed},
            {"disable_does_not_interrupt_active_run", t_disable_does_not_interrupt_active_run},
            {"person_rest_ends_by_time", t_person_rest_ends_by_time},
            {"old_log_folds_same_state", t_old_log_folds_same_state})
