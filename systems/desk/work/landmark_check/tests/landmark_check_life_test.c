#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/landmark_check/tests/landmark_check_bench.h"

static landmark_check_state landmark_check_life_saved;

static void t_pending_request_starts_when_playbook_loads(ctest_t *test) {
    work_guest_screen_wanted wanted;
    work_guest_landmark_checked checked;
    CHECK(test, landmark_check_bench_open());
    CHECK_EQ_I64(test, landmark_check_bench_request(61u, 2u, 0x44u, 5u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_SCREEN_WANTED), 0u);
    CHECK_EQ_U64(test, landmark_check_phase(landmark_check_bench_state()), 1u);
    CHECK_EQ_I64(test, landmark_check_bench_load_playbook(0x44u, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_SCREEN_WANTED), 1u);
    CHECK(test, landmark_check_bench_get_wanted(0u, &wanted));
    CHECK_EQ_U64(test, wanted.step_num, GUEST_SCREEN_LANDMARK_STEP);
    CHECK_EQ_U64(test, landmark_check_phase(landmark_check_bench_state()), 2u);
    CHECK_EQ_I64(test, landmark_check_bench_frame((uint32_t)GUEST_SCREEN_LANDMARK_STEP, 0x55u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_reply(WORK_QKIND_LANDMARK, WORK_QID_SESSION_ALIVE,
                 WORK_VERIFY_YES, 0x55u), EVTEST_OK);
    CHECK(test, landmark_check_bench_get_checked(0u, &checked));
    CHECK_EQ_U64(test, checked.check_id, 61u);
    CHECK_EQ_U64(test, checked.passed, 1u);
}

static void t_pending_request_clears_when_playbook_has_no_landmark(ctest_t *test) {
    uint8_t hash[WORK_HASH_BYTES];
    CHECK(test, landmark_check_bench_open());
    CHECK_EQ_I64(test, landmark_check_bench_request(62u, 2u, 0x44u, 5u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_load_playbook(0x44u, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_SCREEN_WANTED), 0u);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_LANDMARK_CHECKED), 0u);
    CHECK_EQ_U64(test, landmark_check_phase(landmark_check_bench_state()), 0u);
    landmark_check_bench_fill(hash, WORK_HASH_BYTES, 0x44u);
    CHECK(test, landmark_check_playbook_known(landmark_check_bench_state(), hash));
}

static void t_playbook_without_landmark_asks_nothing(ctest_t *test) {
    CHECK(test, landmark_check_bench_open());
    CHECK_EQ_I64(test, landmark_check_bench_load_playbook(0x44u, 0u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_request(63u, 2u, 0x44u, 5u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_SCREEN_WANTED), 0u);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_LANDMARK_CHECKED), 0u);
    CHECK_EQ_U64(test, landmark_check_phase(landmark_check_bench_state()), 0u);
}

static void t_never_asks_while_run_active(ctest_t *test) {
    CHECK(test, landmark_check_bench_open());
    CHECK_EQ_I64(test, landmark_check_bench_load_playbook(0x11u, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_run_started(5u), EVTEST_OK);
    CHECK(test, landmark_check_run_active(landmark_check_bench_state()));
    CHECK_EQ_I64(test, landmark_check_bench_request(71u, 1u, 0x11u, 9u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_SCREEN_WANTED), 0u);
    CHECK_EQ_U64(test, landmark_check_phase(landmark_check_bench_state()), 0u);
    CHECK_EQ_I64(test, landmark_check_bench_run_ended(5u, WORK_RESULT_DONE), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_request(72u, 1u, 0x11u, 9u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_SCREEN_WANTED), 1u);
}

static void t_run_start_cancels_open_check(ctest_t *test) {
    CHECK(test, landmark_check_bench_open());
    CHECK_EQ_I64(test, landmark_check_bench_load_playbook(0x11u, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_request(73u, 1u, 0x11u, 9u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_frame((uint32_t)GUEST_SCREEN_LANDMARK_STEP, 0x22u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_run_started(6u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_phase(landmark_check_bench_state()), 0u);
    CHECK_EQ_I64(test, landmark_check_bench_reply(WORK_QKIND_LANDMARK, WORK_QID_SESSION_ALIVE,
                 WORK_VERIFY_YES, 0x22u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_LANDMARK_CHECKED), 0u);
}

static void t_unlock_cancels_open_check(ctest_t *test) {
    CHECK(test, landmark_check_bench_open());
    CHECK_EQ_I64(test, landmark_check_bench_load_playbook(0x11u, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_request(74u, 1u, 0x11u, 9u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_frame((uint32_t)GUEST_SCREEN_LANDMARK_STEP, 0x22u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_unlock(), EVTEST_OK);
    CHECK(test, landmark_check_console_unlocked(landmark_check_bench_state()));
    CHECK_EQ_U64(test, landmark_check_phase(landmark_check_bench_state()), 0u);
    CHECK_EQ_I64(test, landmark_check_bench_reply(WORK_QKIND_LANDMARK, WORK_QID_SESSION_ALIVE,
                 WORK_VERIFY_YES, 0x22u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_LANDMARK_CHECKED), 0u);
}

static void t_old_log_events_without_markers_are_ignored(ctest_t *test) {
    CHECK(test, landmark_check_bench_open());
    CHECK_EQ_I64(test, landmark_check_bench_load_playbook(0x11u, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_run_started(8u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_run_ended(8u, WORK_RESULT_DONE), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_frame(1u, 0x22u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_reply(WORK_QKIND_STEP, WORK_QID_SCREEN_MATCHES,
                 WORK_VERIFY_NO, 0x99u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_LANDMARK_CHECKED), 0u);
    CHECK_EQ_U64(test, landmark_check_phase(landmark_check_bench_state()), 0u);
    memcpy(&landmark_check_life_saved, landmark_check_bench_state(), sizeof landmark_check_life_saved);
    CHECK_EQ_I64(test, evtest_kit_refold(landmark_check_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, &landmark_check_life_saved, sizeof landmark_check_life_saved,
                 landmark_check_bench_state(), sizeof landmark_check_life_saved);
}

static void t_started_cancels_open_check_and_preserves_playbooks(ctest_t *test) {
    CHECK(test, landmark_check_bench_open());
    CHECK_EQ_I64(test, landmark_check_bench_load_playbook(0x11u, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_request(75u, 1u, 0x11u, 9u), EVTEST_OK);
    CHECK_EQ_I64(test, evtest_kit_start(landmark_check_bench_kit(), 2u, INT64_C(1700000000000000)), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_phase(landmark_check_bench_state()), 0u);
    CHECK_EQ_I64(test, landmark_check_bench_request(76u, 1u, 0x11u, 9u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_SCREEN_WANTED), 1u);
}

static void t_refold_matches_every_state_field(ctest_t *test) {
    CHECK(test, landmark_check_bench_open());
    CHECK_EQ_I64(test, landmark_check_bench_timeout_set(3u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_load_playbook(0x11u, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_request(77u, 2u, 0x11u, 9u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_frame((uint32_t)GUEST_SCREEN_LANDMARK_STEP, 0x22u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_clock_tick(0u), EVTEST_OK);
    memcpy(&landmark_check_life_saved, landmark_check_bench_state(), sizeof landmark_check_life_saved);
    CHECK_EQ_I64(test, evtest_kit_refold(landmark_check_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, &landmark_check_life_saved, sizeof landmark_check_life_saved,
                 landmark_check_bench_state(), sizeof landmark_check_life_saved);
}

CTEST_SUITE("landmark_check_life",
            {"pending_request_starts_when_playbook_loads", t_pending_request_starts_when_playbook_loads},
            {"pending_request_clears_when_playbook_has_no_landmark",
             t_pending_request_clears_when_playbook_has_no_landmark},
            {"playbook_without_landmark_asks_nothing", t_playbook_without_landmark_asks_nothing},
            {"never_asks_while_run_active", t_never_asks_while_run_active},
            {"run_start_cancels_open_check", t_run_start_cancels_open_check},
            {"unlock_cancels_open_check", t_unlock_cancels_open_check},
            {"old_log_events_without_markers_are_ignored", t_old_log_events_without_markers_are_ignored},
            {"started_cancels_open_check_and_preserves_playbooks",
             t_started_cancels_open_check_and_preserves_playbooks},
            {"refold_matches_every_state_field", t_refold_matches_every_state_field})
