#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/verify_rules/verify_rules.h"

static void verify_rules_make_step(work_step *step, uint8_t kind) {
    memset(step, 0, sizeof *step);
    step->kind = kind;
    step->pos_x = 50;
    step->pos_y = 70;
}

static void t_effective_tries_defaults_clamps_and_keeps(ctest_t *test) {
    CHECK_EQ_U64(test, verify_rules_effective_max_tries(0), 3);
    CHECK_EQ_U64(test, verify_rules_effective_max_tries(1), 1);
    CHECK_EQ_U64(test, verify_rules_effective_max_tries(16), 16);
    CHECK_EQ_U64(test, verify_rules_effective_max_tries(17), 16);
    CHECK_EQ_U64(test, verify_rules_effective_max_tries(UINT16_MAX), 16);
}

static void t_effective_spacing_defaults_clamps_and_keeps(ctest_t *test) {
    CHECK_EQ_U64(test, verify_rules_effective_spacing(0), 60);
    CHECK_EQ_U64(test, verify_rules_effective_spacing(1), 1);
    CHECK_EQ_U64(test, verify_rules_effective_spacing(3600), 3600);
    CHECK_EQ_U64(test, verify_rules_effective_spacing(3601), 3600);
    CHECK_EQ_U64(test, verify_rules_effective_spacing(UINT16_MAX), 3600);
}

static void t_readback_header_validates_counts_address_and_limits(ctest_t *test) {
    work_readback_loaded header = {0};
    header.max_tries = 3;
    header.spacing_ticks = 60;
    header.step_count = 2;
    header.address_step = 1;
    CHECK(test, verify_rules_readback_header_ok(&header, 240));
    CHECK(test, !verify_rules_readback_header_ok(NULL, 240));
    CHECK(test, !verify_rules_readback_header_ok(&header, 239));
    header.step_count = 0;
    CHECK(test, !verify_rules_readback_header_ok(&header, 0));
    header.step_count = 17;
    CHECK(test, !verify_rules_readback_header_ok(&header, 2040));
    header.step_count = 2;
    header.address_step = 2;
    CHECK(test, !verify_rules_readback_header_ok(&header, 240));
    header.address_step = 1;
    header.max_tries = 17;
    CHECK(test, !verify_rules_readback_header_ok(&header, 240));
    header.max_tries = 3;
    header.spacing_ticks = 3601;
    CHECK(test, !verify_rules_readback_header_ok(&header, 240));
}

static void t_readback_steps_validate_count_and_kind(ctest_t *test) {
    work_step steps[2];
    verify_rules_make_step(&steps[0], WORK_STEP_MOVE);
    verify_rules_make_step(&steps[1], WORK_STEP_CLICK);
    CHECK(test, verify_rules_readback_steps_ok(steps, 2));
    CHECK(test, !verify_rules_readback_steps_ok(NULL, 2));
    CHECK(test, !verify_rules_readback_steps_ok(steps, 0));
    CHECK(test, !verify_rules_readback_steps_ok(steps, 17));
    steps[1].kind = 0;
    CHECK(test, !verify_rules_readback_steps_ok(steps, 2));
    steps[1].kind = 7;
    CHECK(test, !verify_rules_readback_steps_ok(steps, 2));
}

static void t_readback_steps_refuse_flags_question_and_reserved(ctest_t *test) {
    work_step steps[2];
    verify_rules_make_step(&steps[0], WORK_STEP_MOVE);
    verify_rules_make_step(&steps[1], WORK_STEP_CLICK);
    steps[1].flags = WORK_STEP_FLAG_SUBMIT;
    CHECK(test, !verify_rules_readback_steps_ok(steps, 2));
    steps[1].flags = 0;
    steps[1].question_code = 9;
    CHECK(test, !verify_rules_readback_steps_ok(steps, 2));
    steps[1].question_code = 8;
    CHECK(test, verify_rules_readback_steps_ok(steps, 2));
    steps[1].reserved[1] = 1;
    CHECK(test, !verify_rules_readback_steps_ok(steps, 2));
}

static void t_readback_tail_matches_steps_and_refuses_tampering(ctest_t *test) {
    work_step steps[2];
    unsigned char tail[2 * WORK_STEP_BYTES];
    verify_rules_make_step(&steps[0], WORK_STEP_MOVE);
    verify_rules_make_step(&steps[1], WORK_STEP_CLICK);
    memcpy(tail, steps, sizeof tail);
    CHECK(test, verify_rules_readback_tail_ok(tail, 240, 2));
    CHECK(test, !verify_rules_readback_tail_ok(NULL, 240, 2));
    CHECK(test, !verify_rules_readback_tail_ok(tail, 240, 0));
    CHECK(test, !verify_rules_readback_tail_ok(tail, 240, 17));
    CHECK(test, !verify_rules_readback_tail_ok(tail, 239, 2));
    steps[1].flags = WORK_STEP_FLAG_SUBMIT;
    memcpy(tail, steps, sizeof tail);
    CHECK(test, !verify_rules_readback_tail_ok(tail, 240, 2));
}

static void t_pack_readback_roundtrip_and_refusals(ctest_t *test) {
    work_readback_loaded header = {0};
    static work_step steps[2];
    static unsigned char buffer[288];
    verify_rules_make_step(&steps[0], WORK_STEP_MOVE);
    verify_rules_make_step(&steps[1], WORK_STEP_CLICK);
    header.max_tries = 4;
    header.spacing_ticks = 10;
    header.step_count = 2;
    header.address_step = 1;
    CHECK_EQ_U64(test, verify_rules_pack_readback(&header, steps, buffer, sizeof buffer), 288);
    CHECK_EQ_MEM(test, buffer, 48, &header, 48);
    CHECK_EQ_MEM(test, buffer + 48, 240, steps, 240);
    CHECK_EQ_U64(test, verify_rules_pack_readback(&header, steps, buffer, 287), 0);
    CHECK_EQ_U64(test, verify_rules_pack_readback(NULL, steps, buffer, sizeof buffer), 0);
    CHECK_EQ_U64(test, verify_rules_pack_readback(&header, steps, NULL, sizeof buffer), 0);
    CHECK_EQ_U64(test, verify_rules_pack_readback(&header, NULL, buffer, sizeof buffer), 0);
    header.address_step = 2;
    CHECK_EQ_U64(test, verify_rules_pack_readback(&header, steps, buffer, sizeof buffer), 0);
    header.address_step = 1;
    header.max_tries = 17;
    CHECK_EQ_U64(test, verify_rules_pack_readback(&header, steps, buffer, sizeof buffer), 0);
    header.max_tries = 4;
    steps[1].flags = WORK_STEP_FLAG_SUBMIT;
    CHECK_EQ_U64(test, verify_rules_pack_readback(&header, steps, buffer, sizeof buffer), 0);
}

static void t_cstr_len_stops_at_limit_and_nul(ctest_t *test) {
    const char text[8] = "abc";
    const char full[3] = {'a', 'b', 'c'};
    CHECK_EQ_U64(test, verify_rules_cstr_len(text, 8), 3);
    CHECK_EQ_U64(test, verify_rules_cstr_len(text, 2), 2);
    CHECK_EQ_U64(test, verify_rules_cstr_len(text, 0), 0);
    CHECK_EQ_U64(test, verify_rules_cstr_len(full, 3), 3);
}

static void t_ref_allowed_type_accepts_field_names(ctest_t *test) {
    CHECK(test, verify_rules_ref_allowed(WORK_STEP_TYPE, "title", 5));
    CHECK(test, verify_rules_ref_allowed(WORK_STEP_TYPE, "event_url", 9));
    CHECK(test, !verify_rules_ref_allowed(WORK_STEP_TYPE, "image_1", 7));
    CHECK(test, !verify_rules_ref_allowed(WORK_STEP_TYPE, "title", 4));
}

static void t_ref_allowed_upload_accepts_slot_names(ctest_t *test) {
    CHECK(test, verify_rules_ref_allowed(WORK_STEP_UPLOAD, "image_1", 7));
    CHECK(test, verify_rules_ref_allowed(WORK_STEP_UPLOAD, "image_4", 7));
    CHECK(test, !verify_rules_ref_allowed(WORK_STEP_UPLOAD, "image_5", 7));
    CHECK(test, !verify_rules_ref_allowed(WORK_STEP_UPLOAD, "title", 5));
    CHECK(test, !verify_rules_ref_allowed(WORK_STEP_MOVE, "title", 5));
    CHECK(test, !verify_rules_ref_allowed(WORK_STEP_TYPE, NULL, 5));
}

static void t_verify_rules_readback_limits_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, WORK_READBACK_STEPS_MAX, 16);
    CHECK_EQ_U64(test, WORK_STEP_BYTES, 120);
    CHECK_EQ_U64(test, WORK_READBACK_LOADED_BYTES, 48);
    CHECK_EQ_U64(test, WORK_READBACK_TRIES_DEFAULT, 3);
    CHECK_EQ_U64(test, WORK_READBACK_TRIES_MAX, 16);
    CHECK_EQ_U64(test, WORK_READBACK_SPACING_DEFAULT, 60);
    CHECK_EQ_U64(test, WORK_READBACK_SPACING_MAX, 3600);
    CHECK_EQ_U64(test, WORK_STEP_MAX, 6);
    CHECK_EQ_U64(test, WORK_QID_MAX, 8);
}

CTEST_SUITE("verify_rules_readback",
            {"effective_tries_defaults_clamps_and_keeps", t_effective_tries_defaults_clamps_and_keeps},
            {"effective_spacing_defaults_clamps_and_keeps", t_effective_spacing_defaults_clamps_and_keeps},
            {"readback_header_validates_counts_address_and_limits",
             t_readback_header_validates_counts_address_and_limits},
            {"readback_steps_validate_count_and_kind", t_readback_steps_validate_count_and_kind},
            {"readback_steps_refuse_flags_question_and_reserved",
             t_readback_steps_refuse_flags_question_and_reserved},
            {"readback_tail_matches_steps_and_refuses_tampering",
             t_readback_tail_matches_steps_and_refuses_tampering},
            {"pack_readback_roundtrip_and_refusals", t_pack_readback_roundtrip_and_refusals},
            {"cstr_len_stops_at_limit_and_nul", t_cstr_len_stops_at_limit_and_nul},
            {"ref_allowed_type_accepts_field_names", t_ref_allowed_type_accepts_field_names},
            {"ref_allowed_upload_accepts_slot_names", t_ref_allowed_upload_accepts_slot_names},
            {"verify_rules_readback_limits_pinned", t_verify_rules_readback_limits_pinned})
