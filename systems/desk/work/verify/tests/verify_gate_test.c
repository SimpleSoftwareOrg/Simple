#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/verify/tests/verify_bench.h"

static void vb_gate_setup(ctest_t *test, uint8_t flags, uint8_t content_seed, uint8_t typed_seed) {
    static work_step steps[3];
    vb_make_step(&steps[0], WORK_STEP_TYPE, 0);
    vb_make_step(&steps[1], WORK_STEP_WAIT, WORK_STEP_FLAG_PREVIEW);
    vb_make_step(&steps[2], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT);
    CHECK(test, vb_open());
    CHECK_EQ_I64(test, vb_load_playbook(steps, 3, 2), EVTEST_OK);
    CHECK_EQ_I64(test, vb_start_run(1, flags, content_seed), EVTEST_OK);
    if (typed_seed != 0u) CHECK_EQ_I64(test, vb_typed(1, 0, typed_seed), EVTEST_OK);
}

static void t_gate_refused_without_preview_pass(ctest_t *test) {
    vb_gate_setup(test, 0, 77, 77);
    CHECK_EQ_I64(test, vb_step_ended(1, 1, 1), EVTEST_OK);
    CHECK(test, vb_out_gate_refused(2));
    CHECK(test, !verify_gate_is_open(vb_state()));
    CHECK_EQ_U64(test, verify_gate_state(vb_state()), 2);
    CHECK_EQ_U64(test, verify_gate_refuse_reason(vb_state()), 2);
}

static void t_gate_refused_on_approval_hash_mismatch_and_missing(ctest_t *test) {
    const uint8_t fields[1] = {1};
    vb_ask ask = {1, 1, 55, 5};
    vb_gate_setup(test, 0, 77, 88);
    CHECK_EQ_I64(test, vb_preview(ask, fields, 1), EVTEST_OK);
    CHECK_EQ_I64(test, vb_answer(ask, 1), EVTEST_OK);
    CHECK(test, vb_out_gate_refused(3));
    CHECK(test, !verify_gate_is_open(vb_state()));
    CHECK_EQ_U64(test, verify_gate_refuse_reason(vb_state()), 3);
    vb_gate_setup(test, 0, 77, 0);
    CHECK(test, !verify_has_typed_hash(vb_state()));
    CHECK_EQ_I64(test, vb_preview(ask, fields, 1), EVTEST_OK);
    CHECK_EQ_I64(test, vb_answer(ask, 1), EVTEST_OK);
    CHECK(test, vb_out_gate_refused(3));
}

static void t_gate_refused_on_console_lock_since_preview(ctest_t *test) {
    const uint8_t fields[1] = {1};
    vb_ask ask = {1, 1, 55, 5};
    vb_gate_setup(test, 0, 77, 77);
    CHECK_EQ_I64(test, vb_preview(ask, fields, 1), EVTEST_OK);
    CHECK_EQ_I64(test, vb_lock(), EVTEST_OK);
    CHECK_EQ_I64(test, vb_unlock(), EVTEST_OK);
    CHECK(test, verify_console_locked_since_preview(vb_state()));
    CHECK_EQ_I64(test, vb_answer(ask, 1), EVTEST_OK);
    CHECK(test, vb_out_gate_refused(4));
    CHECK(test, !verify_gate_is_open(vb_state()));
    CHECK_EQ_U64(test, verify_gate_refuse_reason(vb_state()), 4);
}

static void t_gate_opens_once_and_closes_after_one_submit(ctest_t *test) {
    const uint8_t fields[1] = {1};
    vb_ask ask = {1, 1, 55, 5};
    vb_ask retry = {1, 1, 66, 5};
    vb_gate_setup(test, 0, 77, 77);
    CHECK_EQ_I64(test, vb_preview(ask, fields, 1), EVTEST_OK);
    CHECK_EQ_I64(test, vb_answer(ask, 1), EVTEST_OK);
    CHECK(test, vb_has_kind(WORK_GATE_OPENED));
    CHECK(test, verify_gate_is_open(vb_state()));
    CHECK(test, verify_gate_opened_once(vb_state()));
    CHECK_EQ_U64(test, verify_gate_state(vb_state()), 1);
    CHECK_EQ_I64(test, vb_step_started(1, 2, 1), EVTEST_OK);
    CHECK(test, vb_out_gate_refused(1));
    CHECK(test, !verify_gate_is_open(vb_state()));
    CHECK_EQ_U64(test, verify_gate_state(vb_state()), 5);
    CHECK_EQ_I64(test, vb_preview(retry, fields, 1), EVTEST_OK);
    CHECK(test, vb_has_kind(WORK_REJECTED));
    CHECK(test, !vb_has_kind(WORK_GATE_OPENED));
}

static void t_gate_closes_when_console_locks_after_open(ctest_t *test) {
    const uint8_t fields[1] = {1};
    vb_ask ask = {1, 1, 55, 5};
    vb_gate_setup(test, 0, 77, 77);
    CHECK_EQ_I64(test, vb_preview(ask, fields, 1), EVTEST_OK);
    CHECK_EQ_I64(test, vb_answer(ask, 1), EVTEST_OK);
    CHECK(test, verify_gate_is_open(vb_state()));
    CHECK_EQ_I64(test, vb_lock(), EVTEST_OK);
    CHECK(test, vb_out_gate_refused(4));
    CHECK(test, !verify_gate_is_open(vb_state()));
}

static void t_prepare_only_waits_for_person_with_frame_hash(ctest_t *test) {
    const uint8_t fields[1] = {1};
    vb_ask ask = {1, 1, 61, 5};
    vb_gate_setup(test, 2, 77, 77);
    CHECK_EQ_I64(test, vb_preview(ask, fields, 1), EVTEST_OK);
    CHECK_EQ_I64(test, vb_answer(ask, 1), EVTEST_OK);
    CHECK(test, !vb_has_kind(WORK_GATE_OPENED));
    CHECK(test, vb_out_gate_refused(1));
    CHECK(test, vb_out_gate_result(3, 6, 61));
    CHECK_EQ_U64(test, verify_gate_state(vb_state()), 3);
}

static void t_dry_run_refuses_gate_and_ends_done_dry(ctest_t *test) {
    const uint8_t fields[1] = {1};
    vb_ask ask = {1, 1, 62, 5};
    vb_gate_setup(test, 1, 77, 77);
    CHECK_EQ_I64(test, vb_preview(ask, fields, 1), EVTEST_OK);
    CHECK_EQ_I64(test, vb_answer(ask, 1), EVTEST_OK);
    CHECK(test, !vb_has_kind(WORK_GATE_OPENED));
    CHECK(test, vb_out_gate_refused(1));
    CHECK(test, vb_out_gate_result(4, 5, 62));
    CHECK_EQ_U64(test, verify_gate_state(vb_state()), 4);
}

CTEST_SUITE("verify_gate",
            {"gate_refused_without_preview_pass", t_gate_refused_without_preview_pass},
            {"gate_refused_on_approval_hash_mismatch_and_missing",
             t_gate_refused_on_approval_hash_mismatch_and_missing},
            {"gate_refused_on_console_lock_since_preview", t_gate_refused_on_console_lock_since_preview},
            {"gate_opens_once_and_closes_after_one_submit", t_gate_opens_once_and_closes_after_one_submit},
            {"gate_closes_when_console_locks_after_open", t_gate_closes_when_console_locks_after_open},
            {"prepare_only_waits_for_person_with_frame_hash",
             t_prepare_only_waits_for_person_with_frame_hash},
            {"dry_run_refuses_gate_and_ends_done_dry", t_dry_run_refuses_gate_and_ends_done_dry})
