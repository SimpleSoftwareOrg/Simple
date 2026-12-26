#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/console_lock/tests/console_lock_bench.h"

static void t_unlock_requires_passed_landmark(ctest_t *test) {
    guest_console_landmark_wanted wanted;
    uint8_t expected_hash[32];
    clk_bench_fill_hash(expected_hash, 0x33u);
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_settings(10u, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_landmark_set(7u, 101u, 0x33u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(10), GUEST_CONSOLE_PROBE_HELD), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(20), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK(test, clk_bench_out_wanted(&wanted));
    CHECK_EQ_U64(test, wanted.site_id, 7);
    CHECK_EQ_U64(test, wanted.landmark_code, 101);
    CHECK_EQ_MEM(test, wanted.playbook_hash, 32, expected_hash, 32);
    CHECK(test, !console_lock_work_allowed(clk_bench_state()));
    CHECK_EQ_U64(test, console_lock_reason(clk_bench_state()), 7);
    CHECK_EQ_I64(test, clk_bench_landmark_checked(wanted.check_id, 7u, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 1);
    CHECK_EQ_U64(test, clk_bench_out_kind(0u), 4116);
    CHECK(test, console_lock_work_allowed(clk_bench_state()));
    CHECK_EQ_U64(test, console_lock_last_landmark(clk_bench_state()), 1);
}

static void t_rest_period_delays_landmark_request(ctest_t *test) {
    guest_console_landmark_wanted wanted;
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_settings(40u, 30u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_landmark_set(1u, 42u, 0x11u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(1), GUEST_CONSOLE_PROBE_HELD), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(2), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 1);
    CHECK_EQ_U64(test, clk_bench_out_kind(0u), GUEST_CLOCK_WAKE);
    CHECK_EQ_U64(test, console_lock_reason(clk_bench_state()), 5);
    CHECK_EQ_I64(test, clk_bench_ticks(29u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK_EQ_U64(test, console_lock_reason(clk_bench_state()), 5);
    CHECK_EQ_I64(test, clk_bench_tick(0u), EVTEST_OK);
    CHECK(test, clk_bench_out_wanted(&wanted));
    CHECK_EQ_U64(test, wanted.site_id, 1);
    CHECK_EQ_U64(test, wanted.landmark_code, 42);
}

static void t_failed_landmark_stops_for_signin_once(ctest_t *test) {
    guest_console_landmark_wanted wanted;
    guest_console_stop_requested stop;
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_settings(10u, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_landmark_set(4u, 77u, 0x55u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(10), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK(test, clk_bench_out_wanted(&wanted));
    CHECK_EQ_I64(test, clk_bench_landmark_checked(wanted.check_id, 4u, 0u), EVTEST_OK);
    CHECK(test, clk_bench_out_stop(&stop));
    CHECK_EQ_U64(test, stop.reason, 1);
    CHECK_EQ_U64(test, stop.site_id, 4);
    CHECK(test, !console_lock_work_allowed(clk_bench_state()));
    CHECK_EQ_U64(test, console_lock_reason(clk_bench_state()), 8);
    CHECK_EQ_U64(test, console_lock_last_landmark(clk_bench_state()), 2);
    CHECK_EQ_I64(test, clk_bench_landmark_checked(wanted.check_id, 4u, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK_EQ_I64(test, clk_bench_tick(0u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
}

static void t_all_sites_must_pass_before_unlock(ctest_t *test) {
    guest_console_landmark_wanted first;
    guest_console_landmark_wanted second;
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_settings(10u, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_landmark_set(1u, 11u, 0x01u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_landmark_set(2u, 22u, 0x02u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(5), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK(test, clk_bench_out_wanted(&first));
    CHECK_EQ_U64(test, first.site_id, 1);
    CHECK_EQ_I64(test, clk_bench_landmark_checked(first.check_id, 1u, 1u), EVTEST_OK);
    CHECK(test, clk_bench_out_wanted(&second));
    CHECK_EQ_U64(test, second.site_id, 2);
    CHECK_EQ_U64(test, second.landmark_code, 22);
    CHECK(test, !console_lock_work_allowed(clk_bench_state()));
    CHECK_EQ_I64(test, clk_bench_landmark_checked(second.check_id, 2u, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 1);
    CHECK_EQ_U64(test, clk_bench_out_kind(0u), 4116);
    CHECK(test, console_lock_work_allowed(clk_bench_state()));
}

static void t_no_configured_landmark_stays_locked(ctest_t *test) {
    guest_console_landmark_wanted wanted;
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_settings(10u, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(10), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 1);
    CHECK_EQ_U64(test, clk_bench_out_kind(0u), GUEST_CLOCK_WAKE);
    CHECK(test, !console_lock_work_allowed(clk_bench_state()));
    CHECK_EQ_U64(test, console_lock_reason(clk_bench_state()), 6);
    CHECK_EQ_I64(test, clk_bench_landmark_set(9u, 90u, 0x90u), EVTEST_OK);
    CHECK(test, clk_bench_out_wanted(&wanted));
    CHECK_EQ_U64(test, wanted.site_id, 9);
}

static void t_stale_landmark_reply_is_ignored(ctest_t *test) {
    guest_console_landmark_wanted wanted;
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_settings(10u, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_landmark_set(3u, 33u, 0x33u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(1), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK(test, clk_bench_out_wanted(&wanted));
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(2), GUEST_CONSOLE_PROBE_HELD), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 1);
    CHECK_EQ_U64(test, clk_bench_out_kind(0u), 4115);
    CHECK_EQ_I64(test, clk_bench_landmark_checked(wanted.check_id, 3u, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK(test, !console_lock_work_allowed(clk_bench_state()));
}

static console_lock_state landmark_saved;

static void t_restart_refold_preserves_state_and_emits_nothing(ctest_t *test) {
    guest_console_landmark_wanted wanted;
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_settings(20u, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_landmark_set(5u, 55u, 0x55u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(10), GUEST_CONSOLE_PROBE_HELD), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_ticks(3u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(20), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK(test, clk_bench_out_wanted(&wanted));
    CHECK_EQ_I64(test, clk_bench_landmark_checked(wanted.check_id, 5u, 1u), EVTEST_OK);
    memcpy(&landmark_saved, clk_bench_state(), sizeof landmark_saved);
    CHECK_EQ_I64(test, evtest_kit_refold(clk_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, &landmark_saved, sizeof landmark_saved, clk_bench_state(), sizeof landmark_saved);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(30), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK(test, console_lock_work_allowed(clk_bench_state()));
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(40), GUEST_CONSOLE_PROBE_HELD), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 1);
    CHECK_EQ_U64(test, clk_bench_out_kind(0u), 4115);
}

static void t_timeout_during_rest_recovers_only_after_new_rest_and_landmark(ctest_t *test) {
    guest_console_landmark_wanted wanted;
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_settings(2u, 2u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_landmark_set(1u, 10u, 0x10u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(1), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_ticks(3u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_out_kind(0u), 4115);
    CHECK_EQ_U64(test, console_lock_reason(clk_bench_state()), 4);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(2), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK_EQ_U64(test, console_lock_reason(clk_bench_state()), 5);
    CHECK_EQ_I64(test, clk_bench_tick(0u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK_EQ_I64(test, clk_bench_tick(0u), EVTEST_OK);
    CHECK(test, clk_bench_out_wanted(&wanted));
    CHECK_EQ_U64(test, wanted.site_id, 1);
}

static void t_restart_locks_console_until_first_probe(ctest_t *test) {
    guest_console_landmark_wanted wanted;
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_settings(20u, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_landmark_set(5u, 55u, 0x55u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(10), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK(test, clk_bench_out_wanted(&wanted));
    CHECK_EQ_I64(test, clk_bench_landmark_checked(wanted.check_id, 5u, 1u), EVTEST_OK);
    CHECK(test, console_lock_work_allowed(clk_bench_state()));
    CHECK_EQ_I64(test, clk_bench_restart(2u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 1);
    CHECK_EQ_U64(test, clk_bench_out_kind(0u), 4115);
    CHECK(test, !console_lock_work_allowed(clk_bench_state()));
    CHECK_EQ_U64(test, console_lock_reason(clk_bench_state()), 1);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(20), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK(test, clk_bench_out_wanted(&wanted));
    CHECK(test, !console_lock_work_allowed(clk_bench_state()));
    CHECK_EQ_I64(test, clk_bench_landmark_checked(wanted.check_id, 5u, 1u), EVTEST_OK);
    CHECK(test, console_lock_work_allowed(clk_bench_state()));
}

static void t_restart_when_already_locked_emits_no_duplicate(ctest_t *test) {
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(10), GUEST_CONSOLE_PROBE_HELD), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_out_kind(0u), 4115);
    CHECK_EQ_I64(test, clk_bench_restart(2u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK(test, !console_lock_work_allowed(clk_bench_state()));
    CHECK_EQ_U64(test, console_lock_reason(clk_bench_state()), 1);
}

static evtest_rc landmark_take_back(uint16_t site_id) {
    guest_console_landmark_set nothing = {.site_id = site_id};
    return clk_bench_step_raw(GUEST_CONSOLE_LANDMARK_SET, &nothing, sizeof nothing);
}

static void t_a_landmark_taken_back_leaves_nothing_to_check(ctest_t *test) {
    guest_console_landmark_wanted wanted;
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_settings(10u, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_landmark_set(3u, 33u, 0x33u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(1), GUEST_CONSOLE_PROBE_HELD), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(2), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK(test, clk_bench_out_wanted(&wanted));
    CHECK_EQ_I64(test, landmark_take_back(3u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK_EQ_U64(test, clk_bench_state()->site_count, 0);
    CHECK_EQ_U64(test, console_lock_reason(clk_bench_state()), 6);
    CHECK_EQ_I64(test, clk_bench_landmark_checked(wanted.check_id, 3u, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK_EQ_I64(test, clk_bench_tick(0u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK(test, !console_lock_work_allowed(clk_bench_state()));
}

static void t_taking_back_one_of_three_keeps_the_others(ctest_t *test) {
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_landmark_set(1u, 11u, 0x01u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_landmark_set(2u, 22u, 0x02u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_landmark_set(3u, 33u, 0x03u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_take_back(1u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_take_back(9u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_state()->site_count, 2);
    CHECK_EQ_U64(test, clk_bench_state()->sites[0].site_id, 2);
    CHECK_EQ_U64(test, clk_bench_state()->sites[0].landmark_code, 22);
    CHECK_EQ_U64(test, clk_bench_state()->sites[1].site_id, 3);
    CHECK_EQ_U64(test, clk_bench_state()->sites[1].landmark_code, 33);
    CHECK_EQ_U64(test, clk_bench_state()->sites[2].site_id, 0);
}

static void t_taking_back_a_landmark_locks_an_open_console_until_the_rest_passes(ctest_t *test) {
    guest_console_landmark_wanted wanted;
    CHECK(test, clk_bench_open());
    CHECK_EQ_I64(test, clk_bench_settings(10u, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_landmark_set(1u, 11u, 0x01u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_landmark_set(2u, 22u, 0x02u), EVTEST_OK);
    CHECK_EQ_I64(test, clk_bench_probe(INT64_C(5), GUEST_CONSOLE_PROBE_FREE), EVTEST_OK);
    CHECK(test, clk_bench_out_wanted(&wanted));
    CHECK_EQ_I64(test, clk_bench_landmark_checked(wanted.check_id, 1u, 1u), EVTEST_OK);
    CHECK(test, clk_bench_out_wanted(&wanted));
    CHECK_EQ_I64(test, clk_bench_landmark_checked(wanted.check_id, 2u, 1u), EVTEST_OK);
    CHECK(test, console_lock_work_allowed(clk_bench_state()));
    CHECK_EQ_I64(test, landmark_take_back(9u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_outputs(), 0);
    CHECK_EQ_I64(test, landmark_take_back(1u), EVTEST_OK);
    CHECK_EQ_U64(test, clk_bench_out_kind(0u), 4115);
    CHECK(test, !console_lock_work_allowed(clk_bench_state()));
    CHECK_EQ_I64(test, clk_bench_tick(0u), EVTEST_OK);
    CHECK(test, clk_bench_out_wanted(&wanted));
    CHECK_EQ_U64(test, wanted.site_id, 2);
    CHECK_EQ_I64(test, clk_bench_landmark_checked(wanted.check_id, 2u, 1u), EVTEST_OK);
    CHECK(test, console_lock_work_allowed(clk_bench_state()));
}

CTEST_SUITE("console_lock_landmark",
            {"a_landmark_taken_back_leaves_nothing_to_check", t_a_landmark_taken_back_leaves_nothing_to_check},
            {"taking_back_one_of_three_keeps_the_others", t_taking_back_one_of_three_keeps_the_others},
            {"taking_back_a_landmark_locks_an_open_console",
             t_taking_back_a_landmark_locks_an_open_console_until_the_rest_passes},
            {"unlock_requires_passed_landmark", t_unlock_requires_passed_landmark},
            {"rest_period_delays_landmark_request", t_rest_period_delays_landmark_request},
            {"failed_landmark_stops_for_signin_once", t_failed_landmark_stops_for_signin_once},
            {"all_sites_must_pass_before_unlock", t_all_sites_must_pass_before_unlock},
            {"no_configured_landmark_stays_locked", t_no_configured_landmark_stays_locked},
            {"stale_landmark_reply_is_ignored", t_stale_landmark_reply_is_ignored},
            {"restart_refold_preserves_state_and_emits_nothing", t_restart_refold_preserves_state_and_emits_nothing},
            {"timeout_during_rest_recovers_only_after_new_rest_and_landmark",
             t_timeout_during_rest_recovers_only_after_new_rest_and_landmark},
            {"restart_locks_console_until_first_probe", t_restart_locks_console_until_first_probe},
            {"restart_when_already_locked_emits_no_duplicate", t_restart_when_already_locked_emits_no_duplicate})
