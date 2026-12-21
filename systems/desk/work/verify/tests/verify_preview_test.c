#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/verify/tests/verify_bench.h"

static void vb_load_standard_pb(ctest_t *test) {
    static work_step steps[3];
    vb_make_step(&steps[0], WORK_STEP_TYPE, 0);
    vb_make_step(&steps[1], WORK_STEP_WAIT, WORK_STEP_FLAG_PREVIEW);
    vb_make_step(&steps[2], WORK_STEP_CLICK, WORK_STEP_FLAG_SUBMIT);
    CHECK_EQ_I64(test, vb_load_playbook(steps, 3, 2), EVTEST_OK);
}

static void t_preview_asks_one_question_per_field_and_passes(ctest_t *test) {
    const uint8_t fields[5] = {1, 3, 4, 5, 10};
    vb_ask ask = {1, 1, 55, 5};
    work_preview_asked asked;
    uint8_t expected_hash[32];
    CHECK(test, vb_open());
    vb_load_standard_pb(test);
    CHECK_EQ_I64(test, vb_start_run(1, 0, 77), EVTEST_OK);
    CHECK_EQ_I64(test, vb_typed(1, 0, 77), EVTEST_OK);
    CHECK_EQ_I64(test, vb_preview(ask, fields, 5), EVTEST_OK);
    CHECK_EQ_U64(test, verify_preview_state(vb_state()), 1);
    CHECK_EQ_U64(test, verify_preview_field_count(vb_state()), 5);
    for (uint8_t index = 0; index < 5; index++) {
        uint8_t seed = 40u;
        seed += fields[index];
        CHECK(test, vb_has_kind(WORK_PREVIEW_ASKED));
        memcpy(&asked, vb_out_payload(0), sizeof asked);
        vb_fill(expected_hash, 32, seed);
        CHECK_EQ_U64(test, asked.question_code, 5);
        CHECK_EQ_U64(test, asked.field_code, fields[index]);
        CHECK_EQ_MEM(test, asked.field_hash, 32, expected_hash, 32);
        CHECK_EQ_I64(test, vb_answer(ask, 1), EVTEST_OK);
        CHECK_EQ_U64(test, verify_preview_field_result(vb_state(), fields[index]), 1);
    }
    CHECK(test, vb_out_preview_ended(1, 0, 0));
    CHECK_EQ_U64(test, verify_preview_state(vb_state()), 2);
    CHECK(test, verify_gate_is_open(vb_state()));
}

static void t_preview_differs_reports_failing_field(ctest_t *test) {
    const uint8_t fields[5] = {1, 3, 4, 5, 10};
    vb_ask ask = {1, 1, 55, 5};
    for (uint8_t target = 0; target < 5; target++) {
        CHECK(test, vb_open());
        vb_load_standard_pb(test);
        CHECK_EQ_I64(test, vb_start_run(1, 0, 77), EVTEST_OK);
        CHECK_EQ_I64(test, vb_typed(1, 0, 77), EVTEST_OK);
        CHECK_EQ_I64(test, vb_preview(ask, fields, 5), EVTEST_OK);
        for (uint8_t index = 0; index < target; index++) {
            CHECK_EQ_I64(test, vb_answer(ask, 1), EVTEST_OK);
        }
        CHECK_EQ_I64(test, vb_answer(ask, 2), EVTEST_OK);
        CHECK(test, vb_out_preview_ended(0, 3, fields[target]));
        CHECK(test, vb_out_gate_refused(2));
        CHECK_EQ_U64(test, verify_preview_state(vb_state()), 3);
        CHECK_EQ_U64(test, verify_preview_failed_field(vb_state()), fields[target]);
        CHECK_EQ_U64(test, verify_preview_field_result(vb_state(), fields[target]), 2);
        CHECK(test, !verify_gate_is_open(vb_state()));
    }
}

static void t_preview_answer_outside_closed_set_is_unavailable(ctest_t *test) {
    const uint8_t bad_answers[7] = {0, 3, 4, 5, 6, 7, 10};
    const uint8_t fields[2] = {1, 3};
    vb_ask ask = {1, 1, 55, 5};
    for (uint8_t index = 0; index < 7; index++) {
        CHECK(test, vb_open());
        vb_load_standard_pb(test);
        CHECK_EQ_I64(test, vb_start_run(1, 0, 77), EVTEST_OK);
        CHECK_EQ_I64(test, vb_typed(1, 0, 77), EVTEST_OK);
        CHECK_EQ_I64(test, vb_preview(ask, fields, 2), EVTEST_OK);
        CHECK_EQ_I64(test, vb_answer(ask, bad_answers[index]), EVTEST_OK);
        CHECK(test, vb_out_preview_ended(0, 6, 1));
        CHECK(test, vb_out_gate_refused(2));
        CHECK_EQ_U64(test, verify_preview_field_result(vb_state(), 1), 7);
    }
}

static void t_preview_refused_stops_with_refused_reason(ctest_t *test) {
    const uint8_t fields[2] = {1, 3};
    vb_ask ask = {1, 1, 55, 5};
    CHECK(test, vb_open());
    vb_load_standard_pb(test);
    CHECK_EQ_I64(test, vb_start_run(1, 0, 77), EVTEST_OK);
    CHECK_EQ_I64(test, vb_typed(1, 0, 77), EVTEST_OK);
    CHECK_EQ_I64(test, vb_preview(ask, fields, 2), EVTEST_OK);
    CHECK_EQ_I64(test, vb_answer(ask, WORK_VERIFY_REFUSED), EVTEST_OK);
    CHECK(test, vb_out_preview_ended(0, WORK_STOP_VERIFIER_REFUSED, 1));
    CHECK(test, vb_out_gate_refused(2));
    CHECK_EQ_U64(test, verify_preview_state(vb_state()), 3);
    CHECK_EQ_U64(test, verify_preview_field_result(vb_state(), 1), WORK_VERIFY_REFUSED);
    CHECK_EQ_U64(test, verify_preview_failed_field(vb_state()), 1);
    CHECK(test, !verify_gate_is_open(vb_state()));
}

static void t_preview_wrong_frame_or_question_is_unavailable(ctest_t *test) {
    const uint8_t fields[1] = {4};
    vb_ask ask = {1, 1, 55, 5};
    vb_ask bad_frame = {1, 1, 99, 5};
    vb_ask bad_qid = {1, 1, 55, 3};
    CHECK(test, vb_open());
    vb_load_standard_pb(test);
    CHECK_EQ_I64(test, vb_start_run(1, 0, 77), EVTEST_OK);
    CHECK_EQ_I64(test, vb_typed(1, 0, 77), EVTEST_OK);
    CHECK_EQ_I64(test, vb_preview(ask, fields, 1), EVTEST_OK);
    CHECK_EQ_I64(test, vb_answer(bad_frame, 1), EVTEST_OK);
    CHECK(test, vb_out_preview_ended(0, 6, 4));
    CHECK(test, vb_open());
    vb_load_standard_pb(test);
    CHECK_EQ_I64(test, vb_start_run(1, 0, 77), EVTEST_OK);
    CHECK_EQ_I64(test, vb_typed(1, 0, 77), EVTEST_OK);
    CHECK_EQ_I64(test, vb_preview(ask, fields, 1), EVTEST_OK);
    CHECK_EQ_I64(test, vb_answer(bad_qid, 1), EVTEST_OK);
    CHECK(test, vb_out_preview_ended(0, 6, 4));
}

static void t_preview_rejects_duplicate_and_out_of_bounds_fields(ctest_t *test) {
    work_preview_fields header = {0};
    work_field_ref refs[2];
    unsigned char buf[256];
    memset(refs, 0, sizeof refs);
    refs[0].field_code = 1;
    refs[1].field_code = 1;
    header.run_id = 1;
    header.step_index = 1;
    header.field_count = 2;
    CHECK_EQ_U64(test, verify_pack_preview(&header, refs, buf, sizeof buf), 0);
    refs[1].field_code = 11;
    CHECK_EQ_U64(test, verify_pack_preview(&header, refs, buf, sizeof buf), 0);
    CHECK_EQ_U64(test, WORK_PREVIEW_FIELDS_MAX, 12);
    CHECK_EQ_U64(test, WORK_FIELD_MAX, 10);
}

static void t_preview_rejects_corrupt_state(ctest_t *test) {
    static verify_state preset;
    vb_ask ask = {1, 0, 55, 5};
    memset(&preset, 0, sizeof preset);
    preset.active = 1;
    preset.run_id = 1;
    preset.preview_phase = VERIFY_PV_ASKING;
    preset.preview_field_count = 200;
    preset.preview_index = 11;
    preset.pending_qid = WORK_QID_PREVIEW_MATCHES;
    vb_fill(preset.pending_frame_hash, 32, 55);
    CHECK(test, vb_open());
    CHECK(test, vb_preset(&preset));
    CHECK_EQ_I64(test, vb_answer(ask, 1), EVTEST_OK);
    CHECK(test, vb_has_kind(WORK_REJECTED));
    preset.preview_field_count = 2;
    preset.preview_index = 0;
    preset.pending_field_code = 1;
    CHECK(test, vb_open());
    CHECK(test, vb_preset(&preset));
    CHECK_EQ_I64(test, vb_answer(ask, 1), EVTEST_OK);
    CHECK(test, vb_out_preview_ended(0, 6, 0));
}

static void t_preview_typed_fields_match_and_mismatch(ctest_t *test) {
    const uint8_t fields[3] = {1, 4, 3};
    const uint8_t changed[3] = {1, 5, 3};
    vb_ask ask = {1, 1, 55, 5};
    CHECK(test, vb_open());
    vb_load_standard_pb(test);
    CHECK_EQ_I64(test, vb_start_run(1, 0, 77), EVTEST_OK);
    CHECK_EQ_I64(test, vb_typed(1, 1, 77), EVTEST_OK);
    CHECK_EQ_I64(test, vb_typed_fields(1, 1, fields, 3), EVTEST_OK);
    CHECK(test, verify_has_typed_fields(vb_state()));
    CHECK_EQ_I64(test, vb_preview(ask, changed, 3), EVTEST_OK);
    CHECK(test, !vb_has_kind(WORK_PREVIEW_ASKED));
    CHECK(test, vb_out_preview_ended(0, 3, 5));
    CHECK(test, vb_out_gate_refused(2));
    CHECK_EQ_U64(test, verify_preview_failed_field(vb_state()), 5);
    CHECK(test, vb_open());
    vb_load_standard_pb(test);
    CHECK_EQ_I64(test, vb_start_run(1, 0, 77), EVTEST_OK);
    CHECK_EQ_I64(test, vb_typed(1, 1, 77), EVTEST_OK);
    CHECK_EQ_I64(test, vb_typed_fields(1, 1, fields, 3), EVTEST_OK);
    CHECK_EQ_I64(test, vb_preview(ask, fields, 3), EVTEST_OK);
    CHECK(test, vb_has_kind(WORK_PREVIEW_ASKED));
    CHECK_EQ_I64(test, vb_replied(ask, WORK_QKIND_STEP, 2), EVTEST_OK);
    CHECK_EQ_U64(test, vb_outputs(), 0);
    CHECK_EQ_I64(test, vb_replied(ask, WORK_QKIND_PREVIEW, 1), EVTEST_OK);
    CHECK_EQ_I64(test, vb_replied(ask, WORK_QKIND_PREVIEW, 1), EVTEST_OK);
    CHECK_EQ_I64(test, vb_replied(ask, WORK_QKIND_PREVIEW, 1), EVTEST_OK);
    CHECK(test, vb_out_preview_ended(1, 0, 0));
    CHECK(test, verify_gate_is_open(vb_state()));
}

CTEST_SUITE("verify_preview",
            {"preview_asks_one_question_per_field_and_passes",
             t_preview_asks_one_question_per_field_and_passes},
            {"preview_differs_reports_failing_field", t_preview_differs_reports_failing_field},
            {"preview_answer_outside_closed_set_is_unavailable",
             t_preview_answer_outside_closed_set_is_unavailable},
            {"preview_refused_stops_with_refused_reason", t_preview_refused_stops_with_refused_reason},
            {"preview_wrong_frame_or_question_is_unavailable",
             t_preview_wrong_frame_or_question_is_unavailable},
            {"preview_rejects_duplicate_and_out_of_bounds_fields",
             t_preview_rejects_duplicate_and_out_of_bounds_fields},
            {"preview_rejects_corrupt_state", t_preview_rejects_corrupt_state},
            {"preview_typed_fields_match_and_mismatch", t_preview_typed_fields_match_and_mismatch})
