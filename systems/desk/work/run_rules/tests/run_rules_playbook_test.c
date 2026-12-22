#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/run_rules/run_rules.h"

static work_step run_rules_playbook_test_steps[65];
static work_content_field run_rules_playbook_test_fields[10];

static void run_rules_test_playbook_make_steps(work_step *steps, uint16_t count) {
    for (uint16_t index = 0u; index < count; index++) {
        memset(&steps[index], 0, sizeof steps[index]);
        steps[index].kind = WORK_STEP_MOVE;
        steps[index].pos_x = index;
    }
}

static void run_rules_test_playbook_make_step(work_step *step, uint8_t kind) {
    memset(step, 0, sizeof *step);
    step->kind = kind;
}

static void t_run_rules_playbook_header_accepts_edges(ctest_t *test) {
    work_playbook_loaded header = {0};
    header.step_count = 1u;
    header.gate_step = 0u;
    CHECK_EQ_U64(test, run_playbook_header_ok(&header, 120u), 1);
    header.step_count = 64u;
    header.gate_step = 63u;
    header.wait_budget_ticks = 4294967295u;
    header.step_cap = 4294967295u;
    CHECK_EQ_U64(test, run_playbook_header_ok(&header, 7680u), 1);
    header.step_cap = 64u;
    CHECK_EQ_U64(test, run_playbook_header_ok(&header, 7680u), 1);
}

static void t_run_rules_playbook_header_refuses(ctest_t *test) {
    work_playbook_loaded header = {0};
    header.step_count = 1u;
    header.gate_step = 0u;
    CHECK_EQ_U64(test, run_playbook_header_ok(NULL, 120u), 0);
    header.step_count = 0u;
    CHECK_EQ_U64(test, run_playbook_header_ok(&header, 0u), 0);
    header.step_count = 65u;
    header.gate_step = 64u;
    CHECK_EQ_U64(test, run_playbook_header_ok(&header, 7800u), 0);
    header.step_count = 1u;
    header.gate_step = 1u;
    CHECK_EQ_U64(test, run_playbook_header_ok(&header, 120u), 0);
    header.gate_step = 65535u;
    CHECK_EQ_U64(test, run_playbook_header_ok(&header, 120u), 0);
    header.gate_step = 0u;
    CHECK_EQ_U64(test, run_playbook_header_ok(&header, 0u), 0);
    CHECK_EQ_U64(test, run_playbook_header_ok(&header, 119u), 0);
    CHECK_EQ_U64(test, run_playbook_header_ok(&header, 121u), 0);
    header.step_count = 64u;
    header.gate_step = 64u;
    CHECK_EQ_U64(test, run_playbook_header_ok(&header, 7680u), 0);
    header.gate_step = 63u;
    CHECK_EQ_U64(test, run_playbook_header_ok(&header, 7679u), 0);
    CHECK_EQ_U64(test, run_playbook_header_ok(&header, 7681u), 0);
}

static void t_run_rules_steps_array_accepts_edges(ctest_t *test) {
    run_rules_test_playbook_make_steps(run_rules_playbook_test_steps, 64u);
    CHECK_EQ_U64(test, run_steps_array_ok(run_rules_playbook_test_steps, 1u), 1);
    CHECK_EQ_U64(test, run_steps_array_ok(run_rules_playbook_test_steps, 64u), 1);
    for (uint8_t kind = 1u; kind <= 6u; kind++) {
        run_rules_playbook_test_steps[0].kind = kind;
        CHECK_EQ_U64(test, run_steps_array_ok(run_rules_playbook_test_steps, 1u), 1);
    }
}

static void t_run_rules_steps_array_refuses_null_and_counts(ctest_t *test) {
    run_rules_test_playbook_make_steps(run_rules_playbook_test_steps, 64u);
    CHECK_EQ_U64(test, run_steps_array_ok(NULL, 1u), 0);
    CHECK_EQ_U64(test, run_steps_array_ok(NULL, 0u), 0);
    CHECK_EQ_U64(test, run_steps_array_ok(run_rules_playbook_test_steps, 0u), 0);
    CHECK_EQ_U64(test, run_steps_array_ok(run_rules_playbook_test_steps, 65u), 0);
    CHECK_EQ_U64(test, run_steps_array_ok(run_rules_playbook_test_steps, 65535u), 0);
}

static void t_run_rules_steps_array_refuses_bad_steps(ctest_t *test) {
    run_rules_test_playbook_make_steps(run_rules_playbook_test_steps, 64u);
    run_rules_playbook_test_steps[63].kind = 0u;
    CHECK_EQ_U64(test, run_steps_array_ok(run_rules_playbook_test_steps, 64u), 0);
    run_rules_playbook_test_steps[63].kind = 7u;
    CHECK_EQ_U64(test, run_steps_array_ok(run_rules_playbook_test_steps, 64u), 0);
    run_rules_playbook_test_steps[63].kind = 255u;
    CHECK_EQ_U64(test, run_steps_array_ok(run_rules_playbook_test_steps, 64u), 0);
    run_rules_test_playbook_make_steps(run_rules_playbook_test_steps, 2u);
    run_rules_playbook_test_steps[1].question_code = 9u;
    CHECK_EQ_U64(test, run_steps_array_ok(run_rules_playbook_test_steps, 2u), 0);
    run_rules_playbook_test_steps[1].question_code = 255u;
    CHECK_EQ_U64(test, run_steps_array_ok(run_rules_playbook_test_steps, 2u), 0);
    run_rules_playbook_test_steps[1].question_code = 8u;
    run_rules_playbook_test_steps[1].reserved[0] = 1u;
    CHECK_EQ_U64(test, run_steps_array_ok(run_rules_playbook_test_steps, 2u), 0);
    run_rules_playbook_test_steps[1].reserved[0] = 0u;
    run_rules_playbook_test_steps[1].reserved[1] = 1u;
    CHECK_EQ_U64(test, run_steps_array_ok(run_rules_playbook_test_steps, 2u), 0);
    run_rules_playbook_test_steps[1].reserved[1] = 0u;
    run_rules_playbook_test_steps[1].reserved[2] = 1u;
    CHECK_EQ_U64(test, run_steps_array_ok(run_rules_playbook_test_steps, 2u), 0);
    run_rules_playbook_test_steps[0].kind = 7u;
    run_rules_playbook_test_steps[1].reserved[2] = 0u;
    CHECK_EQ_U64(test, run_steps_array_ok(run_rules_playbook_test_steps, 2u), 0);
}

static void t_run_rules_tail_steps_accepts_edges(ctest_t *test) {
    static unsigned char tail[64 * 120];
    run_rules_test_playbook_make_steps(run_rules_playbook_test_steps, 64u);
    memset(tail, 0, sizeof tail);
    memcpy(tail, run_rules_playbook_test_steps, 120u);
    CHECK_EQ_U64(test, run_tail_steps_ok(tail, 120u, 1u), 1);
    memcpy(tail, run_rules_playbook_test_steps, sizeof tail);
    CHECK_EQ_U64(test, run_tail_steps_ok(tail, 7680u, 64u), 1);
}

static void t_run_rules_tail_steps_refuses_null_length_and_step(ctest_t *test) {
    static unsigned char tail[2 * 120];
    work_step bad;
    run_rules_test_playbook_make_steps(run_rules_playbook_test_steps, 2u);
    memcpy(tail, run_rules_playbook_test_steps, sizeof tail);
    CHECK_EQ_U64(test, run_tail_steps_ok(NULL, 120u, 1u), 0);
    CHECK_EQ_U64(test, run_tail_steps_ok(tail, 0u, 1u), 0);
    CHECK_EQ_U64(test, run_tail_steps_ok(tail, 119u, 1u), 0);
    CHECK_EQ_U64(test, run_tail_steps_ok(tail, 121u, 1u), 0);
    CHECK_EQ_U64(test, run_tail_steps_ok(tail, 239u, 2u), 0);
    CHECK_EQ_U64(test, run_tail_steps_ok(tail, 241u, 2u), 0);
    run_rules_test_playbook_make_step(&bad, 7u);
    memcpy(tail + 120u, &bad, 120u);
    CHECK_EQ_U64(test, run_tail_steps_ok(tail, 240u, 2u), 0);
    run_rules_test_playbook_make_step(&bad, WORK_STEP_MOVE);
    bad.question_code = 9u;
    memcpy(tail + 120u, &bad, 120u);
    CHECK_EQ_U64(test, run_tail_steps_ok(tail, 240u, 2u), 0);
    bad.question_code = 0u;
    bad.reserved[1] = 1u;
    memcpy(tail + 120u, &bad, 120u);
    CHECK_EQ_U64(test, run_tail_steps_ok(tail, 240u, 2u), 0);
}

static void t_run_rules_tail_steps_refuses_count_bounds(ctest_t *test) {
    static unsigned char tail[65 * 120];
    run_rules_test_playbook_make_steps(run_rules_playbook_test_steps, 65u);
    memcpy(tail, run_rules_playbook_test_steps, sizeof tail);
    CHECK_EQ_U64(test, run_tail_steps_ok(tail, 0u, 0u), 0);
    CHECK_EQ_U64(test, run_tail_steps_ok(tail, 7800u, 65u), 0);
}

static void t_run_rules_step_is_gate_requires_index_and_flag(ctest_t *test) {
    work_step steps[2] = {0};
    steps[1].flags = WORK_STEP_FLAG_SUBMIT;
    CHECK_EQ_U64(test, run_step_is_gate(steps, 2u, 1u, 1u), 1);
    CHECK_EQ_U64(test, run_step_is_gate(steps, 2u, 1u, 0u), 0);
    steps[1].flags = 0u;
    CHECK_EQ_U64(test, run_step_is_gate(steps, 2u, 1u, 1u), 0);
    CHECK_EQ_U64(test, run_step_is_gate(steps, 2u, 1u, 2u), 0);
    CHECK_EQ_U64(test, run_step_is_gate(steps, 65u, 1u, 64u), 0);
}

static void t_run_rules_step_is_gate_rejects_submit_outside_gate(ctest_t *test) {
    work_step steps[2] = {0};
    steps[0].flags = WORK_STEP_FLAG_SUBMIT;
    CHECK_EQ_U64(test, run_step_is_gate(steps, 2u, 1u, 0u), 0);
}

static void t_run_rules_record_step_code_appends_and_updates(ctest_t *test) {
    uint16_t indices[12] = {0};
    uint8_t codes[13] = {0};
    uint16_t count = 0u;
    codes[12] = 7u;
    run_record_step_code(indices, codes, &count, 5u);
    CHECK_EQ_U64(test, count, 1);
    CHECK_EQ_U64(test, codes[0], 7);
    CHECK_EQ_U64(test, indices[0], 5);
    codes[12] = 3u;
    run_record_step_code(indices, codes, &count, 9u);
    CHECK_EQ_U64(test, count, 2);
    CHECK_EQ_U64(test, codes[1], 3);
    CHECK_EQ_U64(test, indices[1], 9);
    codes[12] = 7u;
    run_record_step_code(indices, codes, &count, 11u);
    CHECK_EQ_U64(test, count, 2);
    CHECK_EQ_U64(test, codes[0], 7);
    CHECK_EQ_U64(test, indices[0], 11);
    CHECK_EQ_U64(test, indices[1], 9);
}

static void t_run_rules_record_step_code_stops_at_capacity(ctest_t *test) {
    uint16_t indices[12] = {0};
    uint8_t codes[13] = {0};
    uint16_t count = 12u;
    for (uint8_t slot = 0u; slot < 12u; slot++) {
        codes[slot] = slot;
        indices[slot] = slot;
    }
    codes[12] = 99u;
    run_record_step_code(indices, codes, &count, 55u);
    CHECK_EQ_U64(test, count, 12);
    CHECK_EQ_U64(test, indices[11], 11);
    CHECK_EQ_U64(test, codes[11], 11);
    codes[12] = 11u;
    run_record_step_code(indices, codes, &count, 77u);
    CHECK_EQ_U64(test, count, 12);
    CHECK_EQ_U64(test, indices[11], 77);
    CHECK_EQ_U64(test, indices[0], 0);
}

static void t_run_rules_job_is_bound_valid_flag_and_id(ctest_t *test) {
    uint8_t first[WORK_JOB_ID_BYTES];
    uint8_t second[WORK_JOB_ID_BYTES];
    memset(first, 0x11, sizeof first);
    memset(second, 0x11, sizeof second);
    CHECK_EQ_U64(test, run_job_is_bound(0u, first, second), 0);
    CHECK_EQ_U64(test, run_job_is_bound(1u, first, second), 1);
    CHECK_EQ_U64(test, run_job_is_bound(2u, first, second), 1);
    CHECK_EQ_U64(test, run_job_is_bound(255u, first, second), 1);
    second[15] = 0x12u;
    CHECK_EQ_U64(test, run_job_is_bound(1u, first, second), 0);
    second[15] = 0x11u;
    second[0] = 0x10u;
    CHECK_EQ_U64(test, run_job_is_bound(1u, first, second), 0);
}

static void t_run_rules_find_bound_field_caps_and_first_match(ctest_t *test) {
    const work_content_field *found;
    memset(run_rules_playbook_test_fields, 0, sizeof run_rules_playbook_test_fields);
    run_rules_playbook_test_fields[0].field_code = 1u;
    run_rules_playbook_test_fields[1].field_code = 3u;
    run_rules_playbook_test_fields[3].field_code = 1u;
    run_rules_playbook_test_fields[8].field_code = 9u;
    run_rules_playbook_test_fields[9].field_code = 10u;
    found = run_find_bound_field(run_rules_playbook_test_fields, 10u, 1u);
    CHECK(test, found == &run_rules_playbook_test_fields[0]);
    found = run_find_bound_field(run_rules_playbook_test_fields, 10u, 9u);
    CHECK(test, found == &run_rules_playbook_test_fields[8]);
    found = run_find_bound_field(run_rules_playbook_test_fields, 10u, 10u);
    CHECK(test, found == NULL);
    found = run_find_bound_field(run_rules_playbook_test_fields, 9u, 9u);
    CHECK(test, found == &run_rules_playbook_test_fields[8]);
    found = run_find_bound_field(run_rules_playbook_test_fields, 0u, 1u);
    CHECK(test, found == NULL);
    found = run_find_bound_field(run_rules_playbook_test_fields, 10u, 42u);
    CHECK(test, found == NULL);
}

CTEST_SUITE("run_rules_playbook",
            {"playbook_header_accepts_edges", t_run_rules_playbook_header_accepts_edges},
            {"playbook_header_refuses", t_run_rules_playbook_header_refuses},
            {"steps_array_accepts_edges", t_run_rules_steps_array_accepts_edges},
            {"steps_array_refuses_null_and_counts", t_run_rules_steps_array_refuses_null_and_counts},
            {"steps_array_refuses_bad_steps", t_run_rules_steps_array_refuses_bad_steps},
            {"tail_steps_accepts_edges", t_run_rules_tail_steps_accepts_edges},
            {"tail_steps_refuses_null_length_and_step", t_run_rules_tail_steps_refuses_null_length_and_step},
            {"tail_steps_refuses_count_bounds", t_run_rules_tail_steps_refuses_count_bounds},
            {"step_is_gate_requires_index_and_flag", t_run_rules_step_is_gate_requires_index_and_flag},
            {"step_is_gate_rejects_submit_outside_gate",
             t_run_rules_step_is_gate_rejects_submit_outside_gate},
            {"record_step_code_appends_and_updates", t_run_rules_record_step_code_appends_and_updates},
            {"record_step_code_stops_at_capacity", t_run_rules_record_step_code_stops_at_capacity},
            {"job_is_bound_valid_flag_and_id", t_run_rules_job_is_bound_valid_flag_and_id},
            {"find_bound_field_caps_and_first_match", t_run_rules_find_bound_field_caps_and_first_match})
