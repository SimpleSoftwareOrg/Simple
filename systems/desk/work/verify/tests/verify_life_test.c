#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/verify/tests/verify_bench.h"

static void verify_life_setup(ctest_t *test, uint16_t max_tries) {
    static work_step pb_steps[3];
    static work_step rb_steps[2];
    vb_make_step(&pb_steps[0], WORK_STEP_TYPE, 0);
    vb_make_step(&pb_steps[1], WORK_STEP_WAIT, WORK_STEP_FLAG_PREVIEW);
    vb_make_step(&pb_steps[2], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT);
    vb_make_step(&rb_steps[0], WORK_STEP_CLICK, 0);
    vb_make_step(&rb_steps[1], WORK_STEP_WAIT, 0);
    CHECK(test, vb_open());
    CHECK_EQ_I64(test, vb_load_playbook(pb_steps, 3, 2), EVTEST_OK);
    CHECK_EQ_I64(test, vb_load_readback(rb_steps, 2, max_tries, 10), EVTEST_OK);
    CHECK_EQ_I64(test, vb_start_run(1, 0, 77), EVTEST_OK);
}

static void t_preview_question_times_out_verifier_unavailable(ctest_t *test) {
    uint8_t fields[1] = {WORK_FIELD_TITLE};
    vb_ask ask = {1, 1, 55, 0};
    verify_life_setup(test, 2);
    CHECK_EQ_U64(test, verify_verify_timeout_limit(vb_state()), 5);
    CHECK_EQ_I64(test, vb_verify_timeout_set(0), EVTEST_OK);
    CHECK(test, vb_has_kind(WORK_REJECTED));
    CHECK_EQ_I64(test, vb_verify_timeout_set(3), EVTEST_OK);
    CHECK_EQ_U64(test, verify_verify_timeout_limit(vb_state()), 3);
    CHECK_EQ_I64(test, vb_preview(ask, fields, 1), EVTEST_OK);
    CHECK(test, vb_has_kind(WORK_PREVIEW_ASKED));
    CHECK(test, vb_has_kind(VB_FOREIGN_CLOCK_WAKE));
    CHECK_EQ_I64(test, vb_clock_tick(10, 9), EVTEST_OK);
    CHECK_EQ_U64(test, verify_verify_wait_ticks(vb_state()), 1);
    CHECK_EQ_U64(test, verify_preview_state(vb_state()), 1);
    CHECK_EQ_I64(test, vb_clock_tick(12, 1), EVTEST_OK);
    CHECK(test, vb_out_preview_ended(0, 6, WORK_FIELD_TITLE));
    CHECK_EQ_U64(test, verify_preview_state(vb_state()), 3);
}

static void t_readback_verify_question_times_out_verifier_unavailable(ctest_t *test) {
    verify_life_setup(test, 2);
    CHECK_EQ_I64(test, vb_verify_timeout_set(2), EVTEST_OK);
    CHECK_EQ_I64(test, vb_step_ended(1, 2, 1), EVTEST_OK);
    CHECK_EQ_I64(test, vb_clock_tick(1, 0), EVTEST_OK);
    CHECK_EQ_I64(test, vb_frame(61, 0), EVTEST_OK);
    CHECK_EQ_I64(test, vb_frame(61, 1), EVTEST_OK);
    CHECK(test, vb_has_kind(WORK_VERIFY_ASKED));
    CHECK_EQ_I64(test, vb_clock_tick(2, 5), EVTEST_OK);
    CHECK_EQ_U64(test, verify_verify_wait_ticks(vb_state()), 1);
    CHECK_EQ_I64(test, vb_clock_tick(3, 0), EVTEST_OK);
    CHECK(test, vb_out_rb_ended(2, 2, 6, 1));
    CHECK_EQ_U64(test, verify_readback_state(vb_state()), 6);
}

static void t_restart_defers_readback_until_unlock_without_resubmit(ctest_t *test) {
    vb_ask ask = {1, 1, 71, 7};
    verify_life_setup(test, 3);
    CHECK_EQ_I64(test, vb_step_ended(1, 2, 1), EVTEST_OK);
    CHECK_EQ_I64(test, vb_restart(), EVTEST_OK);
    CHECK(test, !vb_has_kind(WORK_READBACK_STARTED));
    CHECK(test, !vb_has_kind(WORK_READBACK_ENDED));
    CHECK_EQ_U64(test, verify_readback_state(vb_state()), 7);
    CHECK_EQ_I64(test, vb_clock_tick(5, 0), EVTEST_OK);
    CHECK(test, !vb_has_kind(WORK_READBACK_STARTED));
    CHECK_EQ_I64(test, vb_unlock(), EVTEST_OK);
    CHECK_EQ_U64(test, vb_state()->wake_s, 1);
    CHECK_EQ_I64(test, vb_clock_tick(6, 0), EVTEST_OK);
    CHECK(test, vb_has_kind(WORK_READBACK_STARTED));
    CHECK(test, !vb_any_submit_emitted());
    CHECK_EQ_I64(test, vb_clock_tick(7, 0), EVTEST_OK);
    CHECK_EQ_I64(test, vb_frame(71, 0), EVTEST_OK);
    CHECK_EQ_I64(test, vb_frame(71, 1), EVTEST_OK);
    CHECK_EQ_I64(test, vb_answer(ask, 4), EVTEST_OK);
    CHECK(test, vb_out_rb_ended(1, 0, 0, 2));
}

static void t_restart_deferred_readback_expires_unknown_if_locked(ctest_t *test) {
    verify_life_setup(test, 3);
    CHECK_EQ_U64(test, verify_readback_defer_limit(vb_state()), 600);
    CHECK_EQ_I64(test, vb_rb_wait_set(3), EVTEST_OK);
    CHECK_EQ_U64(test, verify_readback_defer_limit(vb_state()), 3);
    CHECK_EQ_I64(test, vb_restart(), EVTEST_OK);
    CHECK_EQ_I64(test, vb_run_ended(1, 3, 1), EVTEST_OK);
    CHECK(test, !vb_has_kind(WORK_READBACK_STARTED));
    CHECK_EQ_U64(test, verify_readback_state(vb_state()), 7);
    CHECK_EQ_I64(test, vb_tick(2), EVTEST_OK);
    CHECK_EQ_U64(test, verify_readback_state(vb_state()), 7);
    CHECK_EQ_I64(test, vb_tick(1), EVTEST_OK);
    CHECK(test, vb_out_rb_ended(2, 2, 5, 0));
    CHECK_EQ_U64(test, verify_readback_state(vb_state()), 6);
}

static void t_every_wait_starts_after_the_idle_time(ctest_t *test) {
    uint8_t fields[1] = {WORK_FIELD_TITLE};
    vb_ask ask = {1, 1, 55, 0};
    evtest_idle_clock clock = {.time_us = 1000000, .tick_kind = VB_FOREIGN_CLOCK_TICK, .wake_kind = VB_FOREIGN_CLOCK_WAKE};
    verify_life_setup(test, 2);
    CHECK_EQ_I64(test, vb_preview(ask, fields, 1), EVTEST_OK);
    CHECK_EQ_U64(test, evtest_kit_idle(vb_kit(), &clock), EVTEST_IDLE_OK);
}

CTEST_SUITE("verify_life",
            {"preview_question_times_out_verifier_unavailable", t_preview_question_times_out_verifier_unavailable},
            {"readback_verify_question_times_out_verifier_unavailable",
             t_readback_verify_question_times_out_verifier_unavailable},
            {"restart_defers_readback_until_unlock_without_resubmit",
             t_restart_defers_readback_until_unlock_without_resubmit},
            {"restart_deferred_readback_expires_unknown_if_locked",
             t_restart_deferred_readback_expires_unknown_if_locked},
            {"every_wait_starts_after_the_idle_time", t_every_wait_starts_after_the_idle_time})
