#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/work/verify_question/verify_question.h"

static char verify_question_refuse_buffer[1024];
static verify_question_output verify_question_refuse_output;
static const playbook_rect_t verify_question_refuse_region = {0u, 0u, 1280u, 800u};

static uint32_t verify_question_refuse_call(uint8_t question_id, const playbook_rect_t *region,
                                            const verify_question_target *target) {
    verify_question_refuse_output.buffer = verify_question_refuse_buffer;
    verify_question_refuse_output.capacity = sizeof verify_question_refuse_buffer;
    verify_question_refuse_output.prefix_bytes = 7u;
    verify_question_refuse_output.suffix_bytes = 9u;
    return (uint32_t)verify_question_build(question_id, region, target, &verify_question_refuse_output);
}

static bool verify_question_refuse_zero(void) {
    return verify_question_refuse_output.prefix_bytes == 0u && verify_question_refuse_output.suffix_bytes == 0u;
}

static void t_verify_question_unknown_question_id_is_refused(ctest_t *test) {
    static const uint8_t bad_questions[] = {0u, 9u, 255u};
    for (size_t index = 0u; index < sizeof bad_questions; index++) {
        CHECK_EQ_U64(test, verify_question_refuse_call(bad_questions[index], &verify_question_refuse_region, NULL), 1);
        CHECK(test, verify_question_refuse_zero());
    }
}

static void t_verify_question_bad_region_is_refused(ctest_t *test) {
    static const playbook_rect_t bad_regions[] = {
        {0u, 0u, 0u, 800u}, {0u, 0u, 1280u, 0u}, {0u, 0u, 1281u, 800u}, {0u, 0u, 1280u, 801u},
        {1000u, 0u, 281u, 800u}, {0u, 700u, 1u, 101u}, {1280u, 0u, 1u, 1u}, {0u, 800u, 1u, 1u}
    };
    for (size_t index = 0u; index < sizeof bad_regions / sizeof bad_regions[0]; index++) {
        CHECK_EQ_U64(test, verify_question_refuse_call(3u, &bad_regions[index], NULL), 2);
        CHECK(test, verify_question_refuse_zero());
    }
    CHECK_EQ_U64(test, verify_question_refuse_call(3u, NULL, NULL), 2);
    CHECK(test, verify_question_refuse_zero());
}

static void t_verify_question_target_on_no_target_question_is_refused(ctest_t *test) {
    static const uint8_t plain_questions[] = {1u, 2u, 3u, 6u, 7u};
    verify_question_target target = {0};
    target.label = core_str_from_cstr("Publish");
    for (size_t index = 0u; index < sizeof plain_questions; index++) {
        CHECK_EQ_U64(test, verify_question_refuse_call(plain_questions[index], &verify_question_refuse_region, &target), 3);
        CHECK(test, verify_question_refuse_zero());
    }
}

static void t_verify_question_missing_target_is_refused(ctest_t *test) {
    verify_question_target target = {0};
    uint8_t ids[1] = {1u};
    CHECK_EQ_U64(test, verify_question_refuse_call(4u, &verify_question_refuse_region, NULL), 3);
    CHECK(test, verify_question_refuse_zero());
    CHECK_EQ_U64(test, verify_question_refuse_call(5u, &verify_question_refuse_region, NULL), 3);
    CHECK(test, verify_question_refuse_zero());
    CHECK_EQ_U64(test, verify_question_refuse_call(8u, &verify_question_refuse_region, NULL), 3);
    CHECK(test, verify_question_refuse_zero());
    CHECK_EQ_U64(test, verify_question_refuse_call(4u, &verify_question_refuse_region, &target), 3);
    CHECK(test, verify_question_refuse_zero());
    target.label = (core_str_t){verify_question_refuse_buffer, 0u};
    CHECK_EQ_U64(test, verify_question_refuse_call(4u, &verify_question_refuse_region, &target), 3);
    CHECK(test, verify_question_refuse_zero());
    target.label = (core_str_t){0};
    target.step_ids = ids;
    target.step_count = 0u;
    CHECK_EQ_U64(test, verify_question_refuse_call(8u, &verify_question_refuse_region, &target), 3);
    CHECK(test, verify_question_refuse_zero());
    target.step_count = 1u;
    target.step_ids = NULL;
    CHECK_EQ_U64(test, verify_question_refuse_call(8u, &verify_question_refuse_region, &target), 3);
    CHECK(test, verify_question_refuse_zero());
}

static void t_verify_question_extra_member_on_locate_preview_is_refused(ctest_t *test) {
    verify_question_target target = {0};
    uint8_t ids[1] = {1u};
    target.label = core_str_from_cstr("Publish");
    target.field_code = 1u;
    CHECK_EQ_U64(test, verify_question_refuse_call(4u, &verify_question_refuse_region, &target), 3);
    CHECK(test, verify_question_refuse_zero());
    target.field_code = 0u;
    target.step_ids = ids;
    target.step_count = 1u;
    CHECK_EQ_U64(test, verify_question_refuse_call(4u, &verify_question_refuse_region, &target), 3);
    CHECK(test, verify_question_refuse_zero());
    memset(&target, 0, sizeof target);
    target.field_code = 1u;
    target.label = core_str_from_cstr("Publish");
    CHECK_EQ_U64(test, verify_question_refuse_call(5u, &verify_question_refuse_region, &target), 3);
    CHECK(test, verify_question_refuse_zero());
    target.label = (core_str_t){0};
    target.step_ids = ids;
    target.step_count = 1u;
    CHECK_EQ_U64(test, verify_question_refuse_call(5u, &verify_question_refuse_region, &target), 3);
    CHECK(test, verify_question_refuse_zero());
}

static void t_verify_question_extra_member_on_choose_is_refused(ctest_t *test) {
    verify_question_target target = {0};
    uint8_t ids[1] = {1u};
    target.step_ids = ids;
    target.step_count = 1u;
    target.field_code = 1u;
    CHECK_EQ_U64(test, verify_question_refuse_call(8u, &verify_question_refuse_region, &target), 3);
    CHECK(test, verify_question_refuse_zero());
    target.field_code = 0u;
    target.label = core_str_from_cstr("Publish");
    CHECK_EQ_U64(test, verify_question_refuse_call(8u, &verify_question_refuse_region, &target), 3);
    CHECK(test, verify_question_refuse_zero());
}

static void t_verify_question_label_over_64_bytes_is_refused(ctest_t *test) {
    char label[65];
    verify_question_target target = {0};
    memset(label, 'A', sizeof label);
    target.label = (core_str_t){label, sizeof label};
    CHECK_EQ_U64(test, verify_question_refuse_call(4u, &verify_question_refuse_region, &target), 4);
    CHECK(test, verify_question_refuse_zero());
}

static void t_verify_question_unknown_field_code_is_refused(ctest_t *test) {
    static const uint8_t bad_fields[] = {0u, 11u, 255u};
    for (size_t index = 0u; index < sizeof bad_fields; index++) {
        verify_question_target target = {0};
        target.field_code = bad_fields[index];
        CHECK_EQ_U64(test, verify_question_refuse_call(5u, &verify_question_refuse_region, &target), 5);
        CHECK(test, verify_question_refuse_zero());
    }
}

static void t_verify_question_too_many_step_ids_is_refused(ctest_t *test) {
    uint8_t ids[65];
    verify_question_target target = {0};
    for (uint8_t index = 0u; index < 65u; index++) ids[index] = (uint8_t)(index % 64u + 1u);
    target.step_ids = ids;
    target.step_count = 65u;
    CHECK_EQ_U64(test, verify_question_refuse_call(8u, &verify_question_refuse_region, &target), 6);
    CHECK(test, verify_question_refuse_zero());
}

static void t_verify_question_step_id_outside_1_to_64_is_refused(ctest_t *test) {
    uint8_t ids[2] = {1u, 65u};
    verify_question_target target = {0};
    target.step_ids = ids;
    target.step_count = 2u;
    CHECK_EQ_U64(test, verify_question_refuse_call(8u, &verify_question_refuse_region, &target), 3);
    CHECK(test, verify_question_refuse_zero());
}

static void t_verify_question_invalid_label_utf8_is_refused(ctest_t *test) {
    char label[1];
    verify_question_target target = {0};
    label[0] = (char)0xFF;
    target.label = (core_str_t){label, sizeof label};
    CHECK_EQ_U64(test, verify_question_refuse_call(4u, &verify_question_refuse_region, &target), 8);
    CHECK(test, verify_question_refuse_zero());
}

static void t_verify_question_output_capacity_zero_is_refused(ctest_t *test) {
    verify_question_output out = {verify_question_refuse_buffer, 0u, 77u, 88u};
    CHECK_EQ_U64(test, verify_question_build(3u, &verify_question_refuse_region, NULL, &out), 7);
    CHECK_EQ_U64(test, out.prefix_bytes, 0);
    CHECK_EQ_U64(test, out.suffix_bytes, 0);
}

static void t_verify_question_null_output_is_refused(ctest_t *test) {
    verify_question_output out = {NULL, 32u, 77u, 88u};
    CHECK_EQ_U64(test, verify_question_build(1u, &verify_question_refuse_region, NULL, NULL), 9);
    CHECK_EQ_U64(test, verify_question_build(1u, &verify_question_refuse_region, NULL, &out), 9);
    CHECK_EQ_U64(test, out.prefix_bytes, 0);
    CHECK_EQ_U64(test, out.suffix_bytes, 0);
}

CTEST_SUITE("verify_question_refuse",
    {"unknown_question_id_is_refused", t_verify_question_unknown_question_id_is_refused},
    {"bad_region_is_refused", t_verify_question_bad_region_is_refused},
    {"target_on_no_target_question_is_refused", t_verify_question_target_on_no_target_question_is_refused},
    {"missing_target_is_refused", t_verify_question_missing_target_is_refused},
    {"extra_member_on_locate_preview_is_refused", t_verify_question_extra_member_on_locate_preview_is_refused},
    {"extra_member_on_choose_is_refused", t_verify_question_extra_member_on_choose_is_refused},
    {"label_over_64_bytes_is_refused", t_verify_question_label_over_64_bytes_is_refused},
    {"unknown_field_code_is_refused", t_verify_question_unknown_field_code_is_refused},
    {"too_many_step_ids_is_refused", t_verify_question_too_many_step_ids_is_refused},
    {"step_id_outside_1_to_64_is_refused", t_verify_question_step_id_outside_1_to_64_is_refused},
    {"invalid_label_utf8_is_refused", t_verify_question_invalid_label_utf8_is_refused},
    {"output_capacity_zero_is_refused", t_verify_question_output_capacity_zero_is_refused},
    {"null_output_is_refused", t_verify_question_null_output_is_refused})
