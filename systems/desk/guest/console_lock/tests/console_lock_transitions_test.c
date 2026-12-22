#include "ctest/ctest.h"
#include "systems/desk/guest/console_lock/tests/console_lock_bench.h"

static void t_limits_pinned_by_value(ctest_t *test) {
    CHECK_EQ_U64(test, GUEST_CONSOLE_PROBE_LIMIT_DEFAULT, 10);
    CHECK_EQ_U64(test, GUEST_CONSOLE_PROBE_LIMIT_MIN, 2);
    CHECK_EQ_U64(test, GUEST_CONSOLE_PROBE_LIMIT_MAX, 600);
    CHECK_EQ_U64(test, GUEST_CONSOLE_REST_DEFAULT, 30);
    CHECK_EQ_U64(test, GUEST_CONSOLE_REST_MIN, 0);
    CHECK_EQ_U64(test, GUEST_CONSOLE_REST_MAX, 3600);
    CHECK_EQ_U64(test, CONSOLE_SITES_MAX, 32);
    CHECK_EQ_U64(test, GUEST_STOP_SIGNIN, 1);
    CHECK_EQ_U64(test, sizeof(console_lock_state), 1360);
    CHECK_EQ_U64(test, sizeof(console_lock_status), 32);
}

static void t_start_is_held_before_first_probe(ctest_t *test) {
    console_lock_status status;
    CHECK(test, clk_bench_open());
    CHECK(test, !console_lock_work_allowed(clk_bench_state()));
    CHECK_EQ_U64(test, console_lock_reason(clk_bench_state()), 1);
    console_lock_get_status(clk_bench_state(), &status);
    CHECK_EQ_U64(test, status.work_allowed, 0);
    CHECK_EQ_U64(test, status.lock_reason, 1);
    CHECK_EQ_U64(test, status.connect_count, 0);
    CHECK_EQ_U64(test, status.held_ticks, 0);
    CHECK_EQ_U64(test, status.last_landmark, 0);
}

static void t_held_emits_locked_once_and_counts_connection(ctest_t *test) {
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(1000), GUEST_CONSOLE_PROBE_HELD), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 1);
    CHECK_EQ_U64(test, clk_bench_out_kind(0u), 4115);
    CHECK_EQ_U64(test, console_lock_connect_count(clk_bench_state()), 1);
    CHECK_EQ_I64(test, console_lock_last_change_time(clk_bench_state()), 1000);
    CHECK_EQ_U64(test, console_lock_reason(clk_bench_state()), 2);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(2000), GUEST_CONSOLE_PROBE_HELD), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK_EQ_U64(test, console_lock_connect_count(clk_bench_state()), 1);
}

static void t_unknown_probe_fails_closed_once(ctest_t *test) {
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(100), GUEST_CONSOLE_PROBE_UNKNOWN), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 1);
    CHECK_EQ_U64(test, clk_bench_out_kind(0u), 4115);
    CHECK_EQ_U64(test, console_lock_reason(clk_bench_state()), 3);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(200), 99u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK_EQ_U64(test, console_lock_reason(clk_bench_state()), 3);
    CHECK_EQ_U64(test, console_lock_connect_count(clk_bench_state()), 0);
}

static void t_silence_beyond_default_limit_fails_closed_once(ctest_t *test) {
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_ticks(10u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK_EQ_U64(test, console_lock_reason(clk_bench_state()), 1);
    CHECK_EQ_U64(test, console_lock_held_ticks(clk_bench_state()), 10);
    CHECK_EQ_I64(test, clk_bench_tick(0u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 1);
    CHECK_EQ_U64(test, clk_bench_out_kind(0u), 4115);
    CHECK_EQ_U64(test, console_lock_reason(clk_bench_state()), 4);
    CHECK_EQ_U64(test, console_lock_held_ticks(clk_bench_state()), 11);
    CHECK_EQ_I64(test, clk_bench_tick(0u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK_EQ_U64(test, console_lock_held_ticks(clk_bench_state()), 12);
}

static void t_invalid_settings_are_ignored(ctest_t *test) {
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_settings(1u, 10u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_state()->settings_set, 0);
    CHECK_EQ_I64(test, clk_bench_settings(601u, 10u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_state()->settings_set, 0);
    CHECK_EQ_I64(test, clk_bench_settings(10u, 3601u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_state()->settings_set, 0);
    CHECK_EQ_I64(test, clk_bench_settings(2u, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_state()->settings_set, 1);
    CHECK_EQ_I64(test, clk_bench_ticks(2u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK_EQ_I64(test, clk_bench_tick(0u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 1);
    CHECK_EQ_U64(test, clk_bench_out_kind(0u), 4115);
}

static void t_free_then_held_again_counts_two_connections(ctest_t *test) {
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_settings(20u, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(10), GUEST_CONSOLE_PROBE_HELD), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_ticks(5u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(20), GUEST_CONSOLE_PROBE_UNKNOWN), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(30), GUEST_CONSOLE_PROBE_HELD), EVTEST_OK);
    CHECK_EQ_U64(test, console_lock_connect_count(clk_bench_state()), 1);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(40), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(50), GUEST_CONSOLE_PROBE_HELD), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK_EQ_U64(test, console_lock_connect_count(clk_bench_state()), 2);
    CHECK_EQ_U64(test, console_lock_held_ticks(clk_bench_state()), 5);
}

static void t_first_tick_after_free_probe_counts_as_one_second(ctest_t *test) {
    guest_console_landmark_wanted wanted;
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_settings(10u, 3u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_landmark_set(1u, 42u, 0x11u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(10), GUEST_CONSOLE_PROBE_HELD), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(20), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_tick(9u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_state()->rest_remaining, 2);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(30), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_tick(0u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_state()->rest_remaining, 1);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK_EQ_I64(test, clk_bench_tick(0u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_state()->rest_remaining, 0);
    CHECK(test, clk_bench_out_wanted(&wanted));
    CHECK_EQ_U64(test, wanted.site_id, 1);
}

static void t_null_selectors_fail_closed(ctest_t *test) {
    console_lock_status status;
    CHECK(test, !console_lock_work_allowed(NULL));
    CHECK_EQ_U64(test, console_lock_reason(NULL), 1);
    CHECK_EQ_U64(test, console_lock_connect_count(NULL), 0);
    CHECK_EQ_U64(test, console_lock_held_ticks(NULL), 0);
    CHECK_EQ_I64(test, console_lock_last_change_time(NULL), 0);
    CHECK_EQ_U64(test, console_lock_last_landmark(NULL), 0);
    console_lock_get_status(NULL, &status);
    CHECK_EQ_U64(test, status.work_allowed, 0);
    CHECK_EQ_U64(test, status.lock_reason, 1);
}

CTEST_SUITE("console_lock_transitions",
            {"limits_pinned_by_value", t_limits_pinned_by_value},
            {"start_is_held_before_first_probe", t_start_is_held_before_first_probe},
            {"held_emits_locked_once_and_counts_connection", t_held_emits_locked_once_and_counts_connection},
            {"unknown_probe_fails_closed_once", t_unknown_probe_fails_closed_once},
            {"silence_beyond_default_limit_fails_closed_once", t_silence_beyond_default_limit_fails_closed_once},
            {"invalid_settings_are_ignored", t_invalid_settings_are_ignored},
            {"free_then_held_again_counts_two_connections", t_free_then_held_again_counts_two_connections},
            {"first_tick_after_free_probe_counts_as_one_second", t_first_tick_after_free_probe_counts_as_one_second},
            {"null_selectors_fail_closed", t_null_selectors_fail_closed})
