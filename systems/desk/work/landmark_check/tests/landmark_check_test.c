#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/landmark_check/tests/landmark_check_bench.h"

static bool landmark_check_test_to_verify(uint64_t check_id, uint16_t site_id, uint8_t playbook_seed,
                                          uint8_t frame_seed) {
    if (!landmark_check_bench_open()) return false;
    if (landmark_check_bench_load_playbook(playbook_seed, 1u) != EVTEST_OK) return false;
    if (landmark_check_bench_request(check_id, site_id, playbook_seed, 9u) != EVTEST_OK) return false;
    if (landmark_check_bench_count(WORK_GUEST_SCREEN_WANTED) != 1u) return false;
    if (landmark_check_bench_frame((uint32_t)GUEST_SCREEN_LANDMARK_STEP, frame_seed) != EVTEST_OK) return false;
    return landmark_check_bench_count(WORK_VERIFY_ASKED) == 1u;
}

static void t_request_asks_frame_then_session_alive_and_yes_passes(ctest_t *test) {
    work_guest_screen_wanted wanted; work_verify_asked asked;
    work_guest_landmark_checked checked;
    CHECK(test, landmark_check_bench_open());
    CHECK_EQ_I64(test, landmark_check_bench_load_playbook(0x11u, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_request(7u, 3u, 0x11u, 9u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_SCREEN_WANTED), 1u);
    CHECK(test, landmark_check_bench_get_wanted(0u, &wanted));
    CHECK_EQ_U64(test, wanted.step_num, GUEST_SCREEN_LANDMARK_STEP);
    CHECK_EQ_U64(test, wanted.short_lived, 1u);
    CHECK_EQ_U64(test, landmark_check_phase(landmark_check_bench_state()), 2u);
    CHECK_EQ_U64(test, landmark_check_check_id(landmark_check_bench_state()), 7u);
    CHECK_EQ_U64(test, landmark_check_site_id(landmark_check_bench_state()), 3u);
    CHECK_EQ_I64(test, landmark_check_bench_frame((uint32_t)GUEST_SCREEN_LANDMARK_STEP, 0x22u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_VERIFY_ASKED), 1u);
    CHECK(test, landmark_check_bench_get_asked(0u, &asked));
    CHECK_EQ_U64(test, asked.run_id, WORK_LANDMARK_RUN_ID);
    CHECK_EQ_U64(test, asked.step_index, WORK_LANDMARK_STEP_INDEX);
    CHECK_EQ_U64(test, asked.question_code, WORK_QID_SESSION_ALIVE);
    CHECK_EQ_U64(test, asked.frame_hash[0], 0x22u);
    CHECK_EQ_U64(test, landmark_check_phase(landmark_check_bench_state()), 3u);
    CHECK_EQ_I64(test, landmark_check_bench_reply(WORK_QKIND_LANDMARK, WORK_QID_SESSION_ALIVE,
                 WORK_VERIFY_YES, 0x22u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_LANDMARK_CHECKED), 1u);
    CHECK(test, landmark_check_bench_get_checked(0u, &checked));
    CHECK_EQ_U64(test, checked.check_id, 7u);
    CHECK_EQ_U64(test, checked.site_id, 3u);
    CHECK_EQ_U64(test, checked.passed, 1u);
    CHECK_EQ_U64(test, landmark_check_phase(landmark_check_bench_state()), 0u);
}

static void t_no_and_refusal_and_bad_reply_fail_closed(ctest_t *test) {
    static const uint8_t answers[4] = {WORK_VERIFY_NO, WORK_VERIFY_REFUSED, WORK_VERIFY_POINT, 99u};
    for (uint32_t index = 0u; index < 4u; index++) {
        work_guest_landmark_checked checked;
        CHECK(test, landmark_check_test_to_verify(11u + index, 2u, 0x11u, 0x22u));
        CHECK_EQ_I64(test, landmark_check_bench_reply(WORK_QKIND_LANDMARK, WORK_QID_SESSION_ALIVE,
                     answers[index], 0x22u), EVTEST_OK);
        CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_LANDMARK_CHECKED), 1u);
        CHECK(test, landmark_check_bench_get_checked(0u, &checked));
        CHECK_EQ_U64(test, checked.check_id, 11u + index);
        CHECK_EQ_U64(test, checked.passed, 0u);
        CHECK_EQ_U64(test, landmark_check_phase(landmark_check_bench_state()), 0u);
    }
}

static void t_stray_replies_are_ignored(ctest_t *test) {
    work_guest_landmark_checked checked;
    CHECK(test, landmark_check_test_to_verify(5u, 1u, 0x11u, 0x22u));
    CHECK_EQ_I64(test, landmark_check_bench_reply(WORK_QKIND_STEP, WORK_QID_SESSION_ALIVE,
                 WORK_VERIFY_YES, 0x22u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_LANDMARK_CHECKED), 0u);
    CHECK_EQ_I64(test, landmark_check_bench_reply(WORK_QKIND_LANDMARK, WORK_QID_SESSION_ALIVE,
                 WORK_VERIFY_YES, 0x33u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_LANDMARK_CHECKED), 0u);
    CHECK_EQ_I64(test, landmark_check_bench_reply(WORK_QKIND_LANDMARK, WORK_QID_NO_BLOCKER,
                 WORK_VERIFY_YES, 0x22u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_LANDMARK_CHECKED), 0u);
    CHECK_EQ_I64(test, landmark_check_bench_reply(WORK_QKIND_LANDMARK, WORK_QID_SESSION_ALIVE,
                 WORK_VERIFY_YES, 0x22u), EVTEST_OK);
    CHECK(test, landmark_check_bench_get_checked(0u, &checked));
    CHECK_EQ_U64(test, checked.passed, 1u);
}

static void t_timeout_ticks_fail_the_check(ctest_t *test) {
    work_guest_landmark_checked checked;
    CHECK(test, landmark_check_test_to_verify(21u, 4u, 0x11u, 0x22u));
    CHECK_EQ_I64(test, landmark_check_bench_timeout_set(2u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_timeout_ticks(landmark_check_bench_state()), 2u);
    CHECK_EQ_I64(test, landmark_check_bench_clock_tick(0u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_LANDMARK_CHECKED), 0u);
    CHECK_EQ_U64(test, landmark_check_wait_ticks(landmark_check_bench_state()), 1u);
    CHECK_EQ_I64(test, landmark_check_bench_clock_tick(0u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_LANDMARK_CHECKED), 1u);
    CHECK(test, landmark_check_bench_get_checked(0u, &checked));
    CHECK_EQ_U64(test, checked.check_id, 21u);
    CHECK_EQ_U64(test, checked.passed, 0u);
    CHECK_EQ_U64(test, landmark_check_phase(landmark_check_bench_state()), 0u);
}

static void t_work_tick_timeout_and_invalid_setting(ctest_t *test) {
    work_guest_landmark_checked checked;
    CHECK(test, landmark_check_test_to_verify(22u, 4u, 0x11u, 0x22u));
    CHECK_EQ_I64(test, landmark_check_bench_timeout_set(0u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_timeout_set(61u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_timeout_ticks(landmark_check_bench_state()), 5u);
    CHECK_EQ_I64(test, landmark_check_bench_work_tick(4u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_LANDMARK_CHECKED), 0u);
    CHECK_EQ_I64(test, landmark_check_bench_work_tick(1u), EVTEST_OK);
    CHECK(test, landmark_check_bench_get_checked(0u, &checked));
    CHECK_EQ_U64(test, checked.passed, 0u);
}

static void t_lock_during_check_cancels_and_late_answer_is_ignored(ctest_t *test) {
    CHECK(test, landmark_check_test_to_verify(31u, 5u, 0x11u, 0x22u));
    CHECK_EQ_I64(test, landmark_check_bench_lock(), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_phase(landmark_check_bench_state()), 0u);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_LANDMARK_CHECKED), 0u);
    CHECK_EQ_I64(test, landmark_check_bench_reply(WORK_QKIND_LANDMARK, WORK_QID_SESSION_ALIVE,
                 WORK_VERIFY_YES, 0x22u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_LANDMARK_CHECKED), 0u);
    CHECK_EQ_I64(test, landmark_check_bench_request(32u, 5u, 0x11u, 9u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_SCREEN_WANTED), 0u);
    CHECK_EQ_I64(test, landmark_check_bench_unlock(), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_lock(), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_request(33u, 5u, 0x11u, 9u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_SCREEN_WANTED), 1u);
}

static void t_stray_check_ids_are_ignored(ctest_t *test) {
    work_guest_landmark_checked checked;
    CHECK(test, landmark_check_bench_open());
    CHECK_EQ_I64(test, landmark_check_bench_load_playbook(0x11u, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_request(0u, 1u, 0x11u, 9u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_SCREEN_WANTED), 0u);
    CHECK_EQ_I64(test, landmark_check_bench_request(41u, 1u, 0x11u, 9u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_request(42u, 2u, 0x11u, 9u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_SCREEN_WANTED), 0u);
    CHECK_EQ_U64(test, landmark_check_check_id(landmark_check_bench_state()), 41u);
    CHECK_EQ_I64(test, landmark_check_bench_frame((uint32_t)GUEST_SCREEN_LANDMARK_STEP, 0x22u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_reply(WORK_QKIND_LANDMARK, WORK_QID_SESSION_ALIVE,
                 WORK_VERIFY_YES, 0x22u), EVTEST_OK);
    CHECK(test, landmark_check_bench_get_checked(0u, &checked));
    CHECK_EQ_U64(test, checked.check_id, 41u);
}

static void t_two_sites_checked_in_order(ctest_t *test) {
    work_guest_landmark_checked checked;
    CHECK(test, landmark_check_bench_open());
    CHECK_EQ_I64(test, landmark_check_bench_load_playbook(0x11u, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_request(1u, 1u, 0x11u, 3u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_SCREEN_WANTED), 1u);
    CHECK_EQ_I64(test, landmark_check_bench_frame((uint32_t)GUEST_SCREEN_LANDMARK_STEP, 0x22u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_reply(WORK_QKIND_LANDMARK, WORK_QID_SESSION_ALIVE,
                 WORK_VERIFY_YES, 0x22u), EVTEST_OK);
    CHECK(test, landmark_check_bench_get_checked(0u, &checked));
    CHECK_EQ_U64(test, checked.site_id, 1u);
    CHECK_EQ_I64(test, landmark_check_bench_request(2u, 2u, 0x11u, 4u), EVTEST_OK);
    CHECK_EQ_U64(test, landmark_check_bench_count(WORK_GUEST_SCREEN_WANTED), 1u);
    CHECK_EQ_I64(test, landmark_check_bench_frame((uint32_t)GUEST_SCREEN_LANDMARK_STEP, 0x33u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_reply(WORK_QKIND_LANDMARK, WORK_QID_SESSION_ALIVE,
                 WORK_VERIFY_YES, 0x33u), EVTEST_OK);
    CHECK(test, landmark_check_bench_get_checked(0u, &checked));
    CHECK_EQ_U64(test, checked.check_id, 2u);
    CHECK_EQ_U64(test, checked.site_id, 2u);
    CHECK_EQ_U64(test, checked.passed, 1u);
}

static void t_screen_refused_fails_the_check(ctest_t *test) {
    work_guest_landmark_checked checked;
    CHECK(test, landmark_check_bench_open());
    CHECK_EQ_I64(test, landmark_check_bench_load_playbook(0x11u, 1u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_request(51u, 6u, 0x11u, 9u), EVTEST_OK);
    CHECK_EQ_I64(test, landmark_check_bench_screen_refused(1u), EVTEST_OK);
    CHECK(test, landmark_check_bench_get_checked(0u, &checked));
    CHECK_EQ_U64(test, checked.check_id, 51u);
    CHECK_EQ_U64(test, checked.passed, 0u);
    CHECK_EQ_U64(test, landmark_check_phase(landmark_check_bench_state()), 0u);
}

static void t_every_wait_starts_after_the_idle_time(ctest_t *test) {
    evtest_idle_clock clock = {.time_us = 1000000, .tick_kind = LANDMARK_CHECK_BENCH_FOREIGN_TICK, .wake_kind = LANDMARK_CHECK_BENCH_FOREIGN_WAKE};
    CHECK(test, landmark_check_test_to_verify(21u, 4u, 0x11u, 0x22u));
    CHECK_EQ_U64(test, evtest_kit_idle(landmark_check_bench_kit(), &clock), EVTEST_IDLE_OK);
}

CTEST_SUITE("landmark_check",
            {"request_asks_frame_then_session_alive_and_yes_passes",
             t_request_asks_frame_then_session_alive_and_yes_passes},
            {"no_and_refusal_and_bad_reply_fail_closed", t_no_and_refusal_and_bad_reply_fail_closed},
            {"stray_replies_are_ignored", t_stray_replies_are_ignored},
            {"timeout_ticks_fail_the_check", t_timeout_ticks_fail_the_check},
            {"work_tick_timeout_and_invalid_setting", t_work_tick_timeout_and_invalid_setting},
            {"lock_during_check_cancels_and_late_answer_is_ignored",
             t_lock_during_check_cancels_and_late_answer_is_ignored},
            {"stray_check_ids_are_ignored", t_stray_check_ids_are_ignored},
            {"two_sites_checked_in_order", t_two_sites_checked_in_order},
            {"screen_refused_fails_the_check", t_screen_refused_fails_the_check},
            {"every_wait_starts_after_the_idle_time", t_every_wait_starts_after_the_idle_time})
